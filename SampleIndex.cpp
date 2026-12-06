#include "SampleIndex.h"
#include <map>

namespace rs
{

//==============================================================================
namespace NameAnalysis
{

juce::StringArray tokenise (const juce::String& text)
{
    juce::StringArray tokens;
    juce::String current;

    for (auto c : text)
    {
        if (juce::CharacterFunctions::isLetterOrDigit (c) || c == '#')
            current += juce::String::charToString (c);
        else if (current.isNotEmpty())
        {
            tokens.add (current);
            current.clear();
        }
    }
    if (current.isNotEmpty())
        tokens.add (current);
    return tokens;
}

static int asTempo (const juce::String& digits)
{
    if (digits.isEmpty() || ! digits.containsOnly ("0123456789") || digits.length() > 3)
        return 0;
    const int v = digits.getIntValue();
    return (v >= 40 && v <= 250) ? v : 0;
}

int findBpm (const juce::StringArray& tokens)
{
    bool mentionsLoop = false;
    int bareNumber = 0, bareCount = 0;

    for (int i = 0; i < tokens.size(); ++i)
    {
        const auto t = tokens[i].toLowerCase();

        if (t.endsWith ("bpm"))
            if (const int v = asTempo (t.dropLastCharacters (3)); v > 0) return v;
        if (t.startsWith ("bpm"))
            if (const int v = asTempo (t.substring (3)); v > 0) return v;
        if (t == "bpm")
        {
            if (const int v = asTempo (tokens[i - 1]); i > 0 && v > 0) return v;
            if (const int v = asTempo (tokens[i + 1]); i + 1 < tokens.size() && v > 0) return v;
        }

        if (t.startsWith ("loop")) mentionsLoop = true;
        if (const int v = asTempo (t); v >= 60 && v <= 200) { bareNumber = v; ++bareCount; }
    }

    // Un nombre seul (ex. « Loop_Dark_92 ») n'est un tempo que si c'est une boucle et qu'il est unique
    return (mentionsLoop && bareCount == 1) ? bareNumber : 0;
}

juce::String findKey (const juce::StringArray& tokens)
{
    static const char* sharpNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static const int rootSemitone[] = { 9, 11, 0, 2, 4, 5, 7 };   // A B C D E F G

    auto modeFromWord = [] (const juce::String& w) -> int   // 1 mineur, 2 majeur, 0 sinon
    {
        const auto l = w.toLowerCase();
        if (l == "min" || l == "minor" || l == "mineur") return 1;
        if (l == "maj" || l == "major" || l == "majeur") return 2;
        return 0;
    };

    for (int i = 0; i < tokens.size(); ++i)
    {
        const auto& t = tokens[i];
        if (t.isEmpty() || t.length() > 7)
            continue;

        const auto first = t[0];
        const bool upper = first >= 'A' && first <= 'G';
        const bool lower = first >= 'a' && first <= 'g';
        if (! upper && ! lower)
            continue;

        int semitone = rootSemitone[juce::CharacterFunctions::toUpperCase (first) - 'A'];
        int pos = 1;
        if (t.length() > 1 && t[1] == '#')
        {
            ++semitone; ++pos;
        }
        else if (t.length() > 1 && t[1] == 'b')
        {
            const auto rest = t.substring (2);
            if (rest.isEmpty() || rest == "m" || modeFromWord (rest) > 0) { --semitone; ++pos; }
        }

        const auto suffix = t.substring (pos);
        int mode = 0;          // 1 mineur, 2 majeur
        bool explicitMode = false;

        if (suffix.isEmpty())                      mode = 2;
        else if (suffix == "m")                    { mode = 1; explicitMode = true; }
        else if (const int m = modeFromWord (suffix); m > 0) { mode = m; explicitMode = true; }
        else continue;

        // Mode écrit dans le jeton suivant : « A minor », « C_Maj »
        if (! explicitMode && i + 1 < tokens.size())
            if (const int m = modeFromWord (tokens[i + 1]); m > 0) { mode = m; explicitMode = true; }

        // Garde-fous contre les faux positifs (« a », « Be », « Dm » est accepté, « D » seul non)
        const bool afterKeyWord = i > 0 && tokens[i - 1].equalsIgnoreCase ("key");
        if (lower && ! (explicitMode && suffix.length() >= 3) && ! afterKeyWord)
            continue;
        if (! explicitMode && pos == 1 && ! afterKeyWord)
            continue;   // lettre seule : trop ambiguë

        semitone = (semitone + 12) % 12;
        return juce::String (sharpNames[semitone]) + (mode == 1 ? " min" : " maj");
    }
    return {};
}

const juce::StringArray& categories()
{
    static const juce::StringArray list { "Kick", "Snare", "Clap", "Hi-hat", "Cymbale", "Percussion",
                                          "Batterie", "Basse", "Cordes", "Piano", "Pad", "Synth", "Voix",
                                          "Guitare", "Cuivres", "Bois", "FX", "Ambiance" };
    return list;
}

const juce::StringArray& keys()
{
    static const juce::StringArray list = []
    {
        juce::StringArray k;
        for (auto n : { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" })
        {
            k.add (juce::String (n) + " maj");
            k.add (juce::String (n) + " min");
        }
        return k;
    }();
    return list;
}

juce::String findCategory (const juce::StringArray& tokens)
{
    struct Rule { const char* category; std::initializer_list<const char*> prefixes; std::initializer_list<const char*> exact; };
    static const Rule rules[] =
    {
        { "Kick",       { "kick", "kik" },                                        { "bd" } },
        { "Snare",      { "snare", "snr", "rimshot", "rim" },                     { "sd" } },
        { "Clap",       { "clap", "snap" },                                       {} },
        { "Hi-hat",     { "hihat", "hat", "openhat" },                            { "hh", "oh", "ch" } },
        { "Cymbale",    { "crash", "ride", "cymbal", "cymbale", "splash" },       {} },
        { "Percussion", { "perc", "shaker", "tom", "conga", "bongo", "tambourin", "timpani", "taiko", "cajon" }, {} },
        { "Basse",      { "bass", "basse", "808", "sub" },                        {} },
        { "Cordes",     { "string", "violin", "viola", "cello", "violon", "alto", "violoncell", "contrebass", "pizz", "spicc", "orchestr" }, {} },
        { "Piano",      { "piano", "keys", "rhodes", "wurli", "celesta" }, {} },
        { "Pad",        { "pad" },                                                {} },
        { "Synth",      { "synth", "lead", "arp", "pluck", "seq" },               {} },
        { "Voix",       { "vocal", "vox", "voice", "voix", "choir", "chant", "choeur" }, {} },
        { "Guitare",    { "guitar", "guitare", "gtr" },                           {} },
        { "Cuivres",    { "brass", "horn", "trumpet", "trombone", "tuba" },{} },
        { "Bois",       { "flute", "flûte", "oboe", "hautbois", "clarinet", "bassoon", "basson", "woodwind" }, {} },
        { "FX",         { "fx", "sfx", "riser", "impact", "whoosh", "sweep", "hit", "boom", "uplifter", "downlifter", "transition", "braam" }, {} },
        { "Ambiance",   { "ambien", "atmos", "texture", "drone", "field", "foley", "nature", "rain", "wind" }, {} },
        { "Batterie",   { "drum", "beat", "break", "groove", "kit" },             {} },
    };

    for (const auto& rule : rules)
        for (const auto& token : tokens)
        {
            const auto t = token.toLowerCase();
            for (auto e : rule.exact)
                if (t == e) return rule.category;
            for (auto p : rule.prefixes)
                if (t.startsWith (juce::String::fromUTF8 (p))) return rule.category;
        }
    return {};
}

} // namespace NameAnalysis

//==============================================================================
SampleIndex::SampleIndex (juce::File cache)
    : juce::Thread ("Ryvenway Samples scan"), cacheFile (std::move (cache))
{
    formats.registerBasicFormats();
    load();
}

SampleIndex::~SampleIndex()
{
    stopThread (4000);
}

SampleInfo SampleIndex::analyse (const juce::File& file, juce::AudioFormatManager& fm, const juce::String& source)
{
    SampleInfo s;
    s.path = file.getFullPathName();
    s.name = file.getFileNameWithoutExtension();
    s.folder = file.getParentDirectory().getFileName();
    s.source = source;
    s.modified = file.getLastModificationTime().toMilliseconds();

    const auto nameTokens = NameAnalysis::tokenise (s.name);
    auto allTokens = nameTokens;
    auto dir = file.getParentDirectory();
    for (int depth = 0; depth < 3 && dir.exists() && ! dir.isRoot(); ++depth, dir = dir.getParentDirectory())
        allTokens.addArray (NameAnalysis::tokenise (dir.getFileName()));

    s.bpm = NameAnalysis::findBpm (nameTokens);
    if (s.bpm == 0) s.bpm = NameAnalysis::findBpm (allTokens);
    s.key = NameAnalysis::findKey (nameTokens);
    s.category = NameAnalysis::findCategory (nameTokens);
    if (s.category.isEmpty()) s.category = NameAnalysis::findCategory (allTokens);

    if (std::unique_ptr<juce::AudioFormatReader> reader { fm.createReaderFor (file) })
        if (reader->sampleRate > 0)
            s.duration = (double) reader->lengthInSamples / reader->sampleRate;

    bool loopWord = false;
    for (const auto& t : allTokens)
        if (t.toLowerCase().startsWith ("loop")) loopWord = true;
    s.isLoop = loopWord || (s.bpm > 0 && s.duration > 1.0);

    s.searchText = (allTokens.joinIntoString (" ") + " " + s.category + " " + s.key + " " + source).toLowerCase();
    return s;
}

//==============================================================================
void SampleIndex::setFolders (const juce::StringArray& newFolders)
{
    {
        const juce::ScopedLock sl (lock);
        folders = newFolders;
    }
    save();
}

juce::StringArray SampleIndex::getFolders() const
{
    const juce::ScopedLock sl (lock);
    return folders;
}

void SampleIndex::rescan()
{
    stopThread (4000);
    startThread (juce::Thread::Priority::low);
}

int SampleIndex::getNumSamples() const
{
    const juce::ScopedLock sl (lock);
    return (int) samples.size();
}

void SampleIndex::addFile (const juce::File& file, const juce::String& source)
{
    auto info = analyse (file, formats, source);
    {
        const juce::ScopedLock sl (lock);
        for (auto& s : samples)
            if (s.path == info.path) { s = info; info.path.clear(); break; }
        if (info.path.isNotEmpty())
            samples.push_back (info);
    }
    save();
    sendChangeMessage();
}

void SampleIndex::run()
{
    std::map<juce::String, SampleInfo> previous;
    juce::StringArray roots;
    {
        const juce::ScopedLock sl (lock);
        for (const auto& s : samples)
            previous[s.path] = s;
        roots = folders;
    }

    std::vector<SampleInfo> found;
    int sinceUpdate = 0;

    for (const auto& root : roots)
    {
        const juce::File dir (root);
        if (! dir.isDirectory())
            continue;

        for (const auto& entry : juce::RangedDirectoryIterator (dir, true, "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg",
                                                                juce::File::findFiles))
        {
            if (threadShouldExit())
                return;

            const auto file = entry.getFile();
            const auto path = file.getFullPathName();
            const auto it = previous.find (path);

            if (it != previous.end() && it->second.modified == file.getLastModificationTime().toMilliseconds())
                found.push_back (it->second);           // déjà analysé, inchangé
            else
                found.push_back (analyse (file, formats, it != previous.end() ? it->second.source : juce::String()));

            // Premier scan : on affiche les résultats au fur et à mesure
            // (sinon l'ancien index reste visible jusqu'à la fin)
            if (previous.empty() && ++sinceUpdate >= 400)
            {
                sinceUpdate = 0;
                std::vector<SampleInfo> partial (found);
                {
                    const juce::ScopedLock sl (lock);
                    samples.swap (partial);
                }
                sendChangeMessage();
            }
        }
    }

    {
        const juce::ScopedLock sl (lock);
        samples.swap (found);
    }
    save();
    sendChangeMessage();
}

//==============================================================================
std::vector<SampleInfo> SampleIndex::search (const SearchQuery& q) const
{
    const auto words = juce::StringArray::fromTokens (q.text.toLowerCase(), " ", "");
    std::vector<SampleInfo> result;

    const juce::ScopedLock sl (lock);
    for (const auto& s : samples)
    {
        if (q.favouritesOnly && favourites.count (s.path) == 0)          continue;
        if (q.category.isNotEmpty() && s.category != q.category)         continue;
        if (q.key.isNotEmpty() && s.key != q.key)                        continue;
        if (q.kind == 1 && ! s.isLoop)                                   continue;
        if (q.kind == 2 && s.isLoop)                                     continue;
        if (q.bpmMin > 0 && (s.bpm == 0 || s.bpm < q.bpmMin))            continue;
        if (q.bpmMax > 0 && (s.bpm == 0 || s.bpm > q.bpmMax))            continue;

        bool all = true;
        for (const auto& w : words)
            if (w.isNotEmpty() && ! s.searchText.contains (w)) { all = false; break; }
        if (! all)
            continue;

        result.push_back (s);
        if (result.size() >= 20000)
            break;
    }

    std::sort (result.begin(), result.end(), [] (const SampleInfo& a, const SampleInfo& b)
               { return a.name.compareNatural (b.name) < 0; });
    return result;
}

bool SampleIndex::isFavourite (const juce::String& path) const
{
    const juce::ScopedLock sl (lock);
    return favourites.count (path) > 0;
}

void SampleIndex::setFavourite (const juce::String& path, bool shouldBe)
{
    {
        const juce::ScopedLock sl (lock);
        if (shouldBe) favourites.insert (path);
        else          favourites.erase (path);
    }
    save();
}

//==============================================================================
void SampleIndex::load()
{
    const auto json = juce::JSON::parse (cacheFile);
    if (! json.isObject())
        return;

    const juce::ScopedLock sl (lock);
    if (auto* f = json["folders"].getArray())
        for (const auto& v : *f) folders.add (v.toString());
    if (auto* f = json["favourites"].getArray())
        for (const auto& v : *f) favourites.insert (v.toString());
    if (auto* list = json["samples"].getArray())
        for (const auto& v : *list)
        {
            SampleInfo s;
            s.path       = v["path"].toString();
            s.name       = v["name"].toString();
            s.folder     = v["folder"].toString();
            s.category   = v["category"].toString();
            s.key        = v["key"].toString();
            s.source     = v["source"].toString();
            s.searchText = v["search"].toString();
            s.duration   = (double) v["duration"];
            s.bpm        = (int) v["bpm"];
            s.isLoop     = (bool) v["loop"];
            s.modified   = (juce::int64) v["modified"];
            if (s.path.isNotEmpty())
                samples.push_back (s);
        }
}

void SampleIndex::save() const
{
    auto* root = new juce::DynamicObject();
    juce::Array<juce::var> folderList, favList, sampleList;
    {
        const juce::ScopedLock sl (lock);
        for (const auto& f : folders) folderList.add (f);
        for (const auto& f : favourites) favList.add (f);
        for (const auto& s : samples)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("path", s.path);
            o->setProperty ("name", s.name);
            o->setProperty ("folder", s.folder);
            o->setProperty ("category", s.category);
            o->setProperty ("key", s.key);
            o->setProperty ("source", s.source);
            o->setProperty ("search", s.searchText);
            o->setProperty ("duration", s.duration);
            o->setProperty ("bpm", s.bpm);
            o->setProperty ("loop", s.isLoop);
            o->setProperty ("modified", s.modified);
            sampleList.add (juce::var (o));
        }
    }
    root->setProperty ("folders", folderList);
    root->setProperty ("favourites", favList);
    root->setProperty ("samples", sampleList);

    cacheFile.getParentDirectory().createDirectory();
    cacheFile.replaceWithText (juce::JSON::toString (juce::var (root), true));
}

} // namespace rs
