#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

namespace rs
{

/** Un son trouvé sur Freesound. */
struct FreesoundSound
{
    int id = 0;
    juce::String name, username, licenseUrl, licence, tags, type, previewUrl, downloadUrl, pageUrl, tonality;
    double duration = 0.0;
    int bpm = 0;
    bool commercialOk = false;   // CC0 ou CC-BY : utilisable dans une musique vendue
    bool needsCredit = false;    // CC-BY : il faut citer l'auteur
};

struct FreesoundPage
{
    std::vector<FreesoundSound> sounds;
    int total = 0;
    bool hasNext = false;
    juce::String error;
};

struct FreesoundQuery
{
    juce::String text;
    int licenceMode = 1;         // 0 CC0 seulement, 1 utilisable commercialement (CC0 + CC-BY), 2 toutes
    double maxDuration = 0.0;    // 0 = pas de limite
    int sort = 0;                // 0 pertinence, 1 plus téléchargés, 2 mieux notés, 3 plus récents
    int page = 1;
    bool includeDescriptors = true;
};

/**
    Client de l'API Freesound v2 (https://freesound.org/docs/api/).
    - Recherche et aperçus : clé d'API gratuite (Authorization: Token …)
    - Fichiers originaux (WAV, AIFF…) : connexion OAuth2 avec PKCE
    Tout le réseau tourne dans un ThreadPool ; les réponses arrivent sur le thread de l'interface.
*/
class FreesoundClient
{
public:
    FreesoundClient();
    ~FreesoundClient();

    // Réglages (sauvegardés par l'appli)
    juce::String apiKey, clientId, accessToken, refreshToken;
    /** Adresse de redirection : Freesound l'indique quand tu crées tes identifiants d'API. */
    juce::String redirectUri { defaultRedirectUri };
    juce::int64 tokenExpiry = 0;        // millisecondes depuis 1970
    std::function<void()> onTokensChanged;

    bool hasOriginalAccess() const { return accessToken.isNotEmpty(); }

    void search (const FreesoundQuery&, std::function<void (FreesoundPage)> callback);
    void fetchPreview (const FreesoundSound&, std::function<void (juce::File)> callback);
    void download (const FreesoundSound&, const juce::File& folder,
                   std::function<void (juce::File, juce::String error)> callback);

    /** OAuth2 : adresse à ouvrir dans le navigateur, puis code collé par l'utilisateur. */
    juce::URL beginAuthorisation();
    void finishAuthorisation (const juce::String& code, std::function<void (bool ok, juce::String message)> callback);
    void disconnect();

    // Fonctions pures (testées dans tests/)
    static juce::URL buildSearchUrl (const FreesoundQuery&);
    static FreesoundPage parseSearch (const juce::String& json);
    static juce::String licenceName (const juce::String& licenseUrlOrName);
    static juce::String safeFileName (const FreesoundSound&, const juce::String& extension);
    static juce::String codeChallengeFor (const juce::String& verifier);

    static constexpr const char* defaultRedirectUri = "https://freesound.org/home/app_permissions/permission_granted/";

private:
    struct Response { int status = 0; juce::String body; };
    static Response get (const juce::URL&, const juce::String& authHeader);
    bool refreshIfNeeded();
    bool applyTokenResponse (const Response&);
    void post (std::function<void()> fn);

    juce::ThreadPool pool { 3 };
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
    juce::CriticalSection tokenLock;
    juce::String codeVerifier, oauthState;
    juce::File previewCache;
};

} // namespace rs
