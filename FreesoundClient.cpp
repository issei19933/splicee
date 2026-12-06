#include "FreesoundClient.h"
#include <juce_cryptography/juce_cryptography.h>

namespace rs
{

namespace
{
    const juce::String apiBase ("https://freesound.org/apiv2/");

    juce::String base64Url (const void* data, size_t size)
    {
        return juce::Base64::toBase64 (data, size).replaceCharacter ('+', '-')
                                                  .replaceCharacter ('/', '_')
                                                  .removeCharacters ("=");
    }

    juce::String randomToken (int bytes)
    {
        juce::HeapBlock<juce::uint8> b ((size_t) bytes);
        juce::Random r;
        r.setSeedRandomly();
        for (int i = 0; i < bytes; ++i)
            b[i] = (juce::uint8) r.nextInt (256);
        return base64Url (b.get(), (size_t) bytes);
    }

    /** Lance fn sur le thread de l'interface, seulement si le client existe encore. */
    void onMessageThread (const std::shared_ptr<std::atomic<bool>>& alive, std::function<void()> fn)
    {
        juce::MessageManager::callAsync ([alive, fn = std::move (fn)]
        {
            if (alive->load())
                fn();
        });
    }
}

//==============================================================================
FreesoundClient::FreesoundClient()
{
    previewCache = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Ryvenway Samples previews");
    previewCache.createDirectory();
}

FreesoundClient::~FreesoundClient()
{
    alive->store (false);
    pool.removeAllJobs (true, 8000);
}

void FreesoundClient::post (std::function<void()> fn)
{
    pool.addJob (std::move (fn));
}

//==============================================================================
juce::String FreesoundClient::licenceName (const juce::String& l)
{
    const auto s = l.toLowerCase();
    if (s.contains ("zero") || s.contains ("creative commons 0") || s == "cc0")  return "CC0";
    if (s.contains ("sampling"))                                                return "Sampling+";
    if (s.contains ("by-nc") || s.contains ("noncommercial"))                   return "CC-BY-NC";
    if (s.contains ("/by/") || s == "attribution" || s.contains ("by/3") || s.contains ("by/4")) return "CC-BY";
    return l.isEmpty() ? juce::String ("?") : l;
}

juce::URL FreesoundClient::buildSearchUrl (const FreesoundQuery& q)
{
    juce::StringArray filters;
    if (q.licenceMode == 0) filters.add ("license:\"Creative Commons 0\"");
    if (q.licenceMode == 1) filters.add ("license:(\"Creative Commons 0\" OR \"Attribution\")");
    if (q.maxDuration > 0.0) filters.add ("duration:[0 TO " + juce::String (q.maxDuration, 1) + "]");

    static const char* sorts[] = { "score", "downloads_desc", "rating_desc", "created_desc" };
    juce::String fields ("id,name,username,license,tags,type,duration,previews,download,url");
    if (q.includeDescriptors)
        fields << ",bpm,tonality";

    auto url = juce::URL (apiBase + "search/")
                   .withParameter ("query", q.text)
                   .withParameter ("fields", fields)
                   .withParameter ("sort", sorts[juce::jlimit (0, 3, q.sort)])
                   .withParameter ("page", juce::String (juce::jmax (1, q.page)))
                   .withParameter ("page_size", "50");
    if (! filters.isEmpty())
        url = url.withParameter ("filter", filters.joinIntoString (" "));
    return url;
}

FreesoundPage FreesoundClient::parseSearch (const juce::String& json)
{
    FreesoundPage page;
    const auto root = juce::JSON::parse (json);
    if (! root.isObject())
    {
        page.error = juce::String::fromUTF8 ("Réponse illisible de Freesound");
        return page;
    }
    if (root.hasProperty ("detail"))
    {
        page.error = root["detail"].toString();
        return page;
    }

    page.total = (int) root["count"];
    page.hasNext = root["next"].isString() && root["next"].toString().isNotEmpty();

    if (auto* results = root["results"].getArray())
        for (const auto& r : *results)
        {
            FreesoundSound s;
            s.id          = (int) r["id"];
            s.name        = r["name"].toString();
            s.username    = r["username"].toString();
            s.licenseUrl  = r["license"].toString();
            s.licence     = licenceName (s.licenseUrl);
            s.type        = r["type"].toString();
            s.duration    = (double) r["duration"];
            s.downloadUrl = r["download"].toString();
            s.pageUrl     = r["url"].toString();
            s.previewUrl  = r["previews"]["preview-hq-mp3"].toString();
            s.tonality    = r["tonality"].toString();

            const auto bpmValue = r["bpm"];
            if (! bpmValue.isVoid() && (double) bpmValue > 0.0)
                s.bpm = juce::roundToInt ((double) bpmValue);

            juce::StringArray tags;
            if (auto* t = r["tags"].getArray())
                for (const auto& tag : *t) tags.add (tag.toString());
            s.tags = tags.joinIntoString (", ");

            s.commercialOk = s.licence == "CC0" || s.licence == "CC-BY";
            s.needsCredit  = s.licence == "CC-BY";
            if (s.pageUrl.isEmpty() && s.id > 0)
                s.pageUrl = "https://freesound.org/s/" + juce::String (s.id) + "/";
            if (s.id > 0)
                page.sounds.push_back (s);
        }
    return page;
}

juce::String FreesoundClient::safeFileName (const FreesoundSound& s, const juce::String& extension)
{
    auto base = juce::File::createLegalFileName (s.name.upToLastOccurrenceOf (".", false, false));
    if (base.isEmpty()) base = s.name;
    base = base.replaceCharacters ("&#'()", "_____").trim();
    if (base.length() > 80) base = base.substring (0, 80);
    return base + "_" + juce::String (s.id) + "." + extension.trimCharactersAtStart (".");
}

juce::String FreesoundClient::codeChallengeFor (const juce::String& verifier)
{
    const auto utf8 = verifier.toUTF8();
    const juce::SHA256 hash (utf8.getAddress(), utf8.sizeInBytes() - 1);
    const auto raw = hash.getRawData();
    return base64Url (raw.getData(), raw.getSize());
}

//==============================================================================
FreesoundClient::Response FreesoundClient::get (const juce::URL& url, const juce::String& authHeader)
{
    Response r;
    auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                       .withExtraHeaders (authHeader)
                       .withConnectionTimeoutMs (20000)
                       .withStatusCode (&r.status);
    if (auto stream = url.createInputStream (options))
        r.body = stream->readEntireStreamAsString();
    return r;
}

void FreesoundClient::search (const FreesoundQuery& query, std::function<void (FreesoundPage)> callback)
{
    const auto key = apiKey.trim();
    post ([this, query, callback, key]
    {
        const auto header = "Authorization: Token " + key;
        FreesoundPage page;
        if (key.isEmpty())
        {
            page.error = juce::String::fromUTF8 ("Ajoute ta clé d'API Freesound dans l'onglet Réglages.");
        }
        else
        {
            auto r = get (buildSearchUrl (query), header);

            // Si les descripteurs (bpm, tonalité) sont refusés, on recommence sans eux
            if (r.status == 400 && query.includeDescriptors)
            {
                auto q2 = query;
                q2.includeDescriptors = false;
                r = get (buildSearchUrl (q2), header);
            }

            if (r.status == 0)
                page.error = juce::String::fromUTF8 ("Pas de connexion à freesound.org.");
            else if (r.status == 401)
                page.error = juce::String::fromUTF8 ("Clé d'API refusée : vérifie-la dans Réglages.");
            else if (r.status == 429)
                page.error = juce::String::fromUTF8 ("Trop de recherches : Freesound limite le nombre de requêtes, réessaie dans un moment.");
            else
            {
                page = parseSearch (r.body);
                if (r.status >= 400 && page.error.isEmpty())
                    page.error = "Erreur Freesound " + juce::String (r.status);
            }
        }
        onMessageThread (alive, [callback, page] { callback (page); });
    });
}

void FreesoundClient::fetchPreview (const FreesoundSound& sound, std::function<void (juce::File)> callback)
{
    const auto file = previewCache.getChildFile (juce::String (sound.id) + ".mp3");
    if (file.existsAsFile() && file.getSize() > 1000)
    {
        callback (file);
        return;
    }

    post ([this, sound, file, callback]
    {
        bool ok = false;
        if (sound.previewUrl.isNotEmpty())
        {
            // Les aperçus sont publics : pas besoin d'en-tête d'authentification
            int status = 0;
            auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                               .withConnectionTimeoutMs (20000).withStatusCode (&status);
            if (auto in = juce::URL (sound.previewUrl).createInputStream (options))
            {
                const auto tmp = file.withFileExtension (".part");
                tmp.deleteFile();
                {
                    juce::FileOutputStream out (tmp);
                    if (out.openedOk())
                        out.writeFromInputStream (*in, -1);
                }
                ok = status < 400 && tmp.getSize() > 1000 && tmp.moveFileTo (file);
                tmp.deleteFile();
            }
        }
        onMessageThread (alive, [callback, file, ok] { callback (ok ? file : juce::File()); });
    });
}

void FreesoundClient::download (const FreesoundSound& sound, const juce::File& folder,
                                std::function<void (juce::File, juce::String)> callback)
{
    post ([this, sound, folder, callback]
    {
        folder.createDirectory();
        juce::String error;
        juce::File result;

        const bool original = refreshIfNeeded() && hasOriginalAccess() && sound.downloadUrl.isNotEmpty();
        const auto dest = folder.getChildFile (safeFileName (sound, original ? (sound.type.isNotEmpty() ? sound.type : "wav") : "mp3"));

        int status = 0;
        std::unique_ptr<juce::InputStream> in;
        if (original)
        {
            juce::String header;
            {
                const juce::ScopedLock sl (tokenLock);
                header = "Authorization: Bearer " + accessToken;
            }
            in = juce::URL (sound.downloadUrl).createInputStream (
                     juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                         .withExtraHeaders (header).withConnectionTimeoutMs (30000).withStatusCode (&status));
        }
        else if (sound.previewUrl.isNotEmpty())
        {
            in = juce::URL (sound.previewUrl).createInputStream (
                     juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                         .withConnectionTimeoutMs (30000).withStatusCode (&status));
        }

        if (in == nullptr || status >= 400)
        {
            error = status == 401 ? juce::String::fromUTF8 ("Connexion Freesound expirée : reconnecte-toi dans Réglages.")
                                  : juce::String::fromUTF8 ("Téléchargement impossible (") + juce::String (status) + ")";
        }
        else
        {
            const auto tmp = dest.withFileExtension (dest.getFileExtension() + ".part");
            tmp.deleteFile();
            {
                juce::FileOutputStream out (tmp);
                if (out.openedOk())
                    out.writeFromInputStream (*in, -1);
            }
            if (tmp.getSize() > 0 && tmp.moveFileTo (dest))
            {
                result = dest;

                // Crédits : obligatoires pour les sons CC-BY, utiles pour tous
                const auto line = dest.getFileName() + "  |  \"" + sound.name + "\" par " + sound.username
                                + "  |  " + sound.licence + "  |  " + sound.pageUrl + "\n";
                folder.getChildFile ("CREDITS.txt").appendText (line, false, false, "\r\n");
            }
            else
                error = juce::String::fromUTF8 ("Impossible d'écrire le fichier dans ") + folder.getFullPathName();
            tmp.deleteFile();
        }

        onMessageThread (alive, [callback, result, error] { callback (result, error); });
    });
}

//==============================================================================
juce::URL FreesoundClient::beginAuthorisation()
{
    codeVerifier = randomToken (48);
    oauthState = randomToken (16);

    return juce::URL (apiBase + "oauth2/authorize/")
               .withParameter ("client_id", clientId.trim())
               .withParameter ("response_type", "code")
               .withParameter ("redirect_uri", redirectUri.trim())
               .withParameter ("code_challenge", codeChallengeFor (codeVerifier))
               .withParameter ("code_challenge_method", "S256")
               .withParameter ("state", oauthState);
}

bool FreesoundClient::applyTokenResponse (const Response& r)
{
    const auto json = juce::JSON::parse (r.body);
    const auto token = json["access_token"].toString();
    if (r.status >= 400 || token.isEmpty())
        return false;

    {
        const juce::ScopedLock sl (tokenLock);
        accessToken = token;
        refreshToken = json["refresh_token"].toString();
        tokenExpiry = juce::Time::currentTimeMillis() + (juce::int64) ((int) json["expires_in"] - 120) * 1000;
    }
    if (onTokensChanged)
        onMessageThread (alive, [this] { onTokensChanged(); });
    return true;
}

void FreesoundClient::finishAuthorisation (const juce::String& pastedCode, std::function<void (bool, juce::String)> callback)
{
    // L'utilisateur peut coller le code seul ou toute l'adresse de la page
    auto code = pastedCode.trim();
    if (code.contains ("code="))
        code = code.fromFirstOccurrenceOf ("code=", false, false).upToFirstOccurrenceOf ("&", false, false);

    const auto verifier = codeVerifier;
    const auto id = clientId.trim();
    const auto redirect = redirectUri.trim();

    post ([this, code, verifier, id, redirect, callback]
    {
        Response r;
        auto url = juce::URL (apiBase + "oauth2/access_token/")
                       .withParameter ("client_id", id)
                       .withParameter ("grant_type", "authorization_code")
                       .withParameter ("code", code)
                       .withParameter ("redirect_uri", redirect)
                       .withParameter ("code_verifier", verifier);
        if (auto in = url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                                                 .withConnectionTimeoutMs (20000).withStatusCode (&r.status)))
            r.body = in->readEntireStreamAsString();

        const bool ok = applyTokenResponse (r);
        const auto message = ok ? juce::String::fromUTF8 ("Connecté : les fichiers originaux sont disponibles.")
                                : juce::String::fromUTF8 ("Connexion refusée (code expiré ou déjà utilisé ?). ") + r.body.substring (0, 160);
        onMessageThread (alive, [callback, ok, message] { callback (ok, message); });
    });
}

bool FreesoundClient::refreshIfNeeded()
{
    juce::String refresh, id;
    {
        const juce::ScopedLock sl (tokenLock);
        if (accessToken.isEmpty())
            return true;
        if (juce::Time::currentTimeMillis() < tokenExpiry)
            return true;
        refresh = refreshToken;
        id = clientId;
    }

    Response r;
    auto url = juce::URL (apiBase + "oauth2/access_token/")
                   .withParameter ("client_id", id)
                   .withParameter ("grant_type", "refresh_token")
                   .withParameter ("refresh_token", refresh);
    if (auto in = url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                                             .withConnectionTimeoutMs (20000).withStatusCode (&r.status)))
        r.body = in->readEntireStreamAsString();

    if (applyTokenResponse (r))
        return true;

    disconnect();      // jeton révoqué ou expiré : on retombe sur les aperçus
    return false;
}

void FreesoundClient::disconnect()
{
    {
        const juce::ScopedLock sl (tokenLock);
        accessToken.clear();
        refreshToken.clear();
        tokenExpiry = 0;
    }
    if (onTokensChanged)
        onMessageThread (alive, [this] { onTokensChanged(); });
}

} // namespace rs
