#include "Panels.h"
#include "Theme.h"

namespace rs
{

namespace
{
    void styleLabel (juce::Label& l, bool dim = true, float size = 13.0f)
    {
        l.setColour (juce::Label::textColourId, dim ? theme::textDim : theme::text);
        l.setFont (juce::FontOptions (size));
    }

    void drawRow (juce::Graphics& g, int row, int w, int h, bool selected)
    {
        if (selected)            g.fillAll (theme::accent.withAlpha (0.28f));
        else if (row % 2 == 1)   g.fillAll (theme::panel.brighter (0.03f));
        juce::ignoreUnused (w, h);
    }

    void drawCellText (juce::Graphics& g, const juce::String& text, int w, int h, juce::Colour c,
                       juce::Justification j = juce::Justification::centredLeft)
    {
        g.setColour (c);
        g.setFont (juce::FontOptions (13.5f));
        g.drawText (text, 6, 0, w - 10, h, j, true);
    }
}

//==============================================================================
juce::File AppContext::downloadFolder() const
{
    const auto stored = settings.getValue ("downloadFolder");
    if (stored.isNotEmpty())
        return juce::File (stored);
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory)
               .getChildFile ("Ryvenway Samples").getChildFile ("Freesound");
}

void AppContext::saveFreesoundSettings()
{
    settings.setValue ("fsApiKey",       freesound.apiKey);
    settings.setValue ("fsClientId",     freesound.clientId);
    settings.setValue ("fsRedirect",     freesound.redirectUri);
    settings.setValue ("fsAccessToken",  freesound.accessToken);
    settings.setValue ("fsRefreshToken", freesound.refreshToken);
    settings.setValue ("fsTokenExpiry",  juce::String (freesound.tokenExpiry));
    settings.saveIfNeeded();
}

//==============================================================================
// Bibliothèque
//==============================================================================
LibraryPanel::LibraryPanel (AppContext& c) : ctx (c)
{
    searchBox.setTextToShowWhenEmpty (juce::String::fromUTF8 ("Rechercher : pad sombre, kick, cello, A min…"), theme::textDim);
    searchBox.onTextChange = [this] { refresh(); };
    searchBox.onReturnKey = [this] { table.grabKeyboardFocus(); };

    categoryBox.addItem (juce::String::fromUTF8 ("Toutes catégories"), 1);
    categoryBox.addItemList (NameAnalysis::categories(), 2);
    categoryBox.setSelectedId (1, juce::dontSendNotification);

    kindBox.addItemList ({ "Tout", "Boucles", "One-shots" }, 1);
    kindBox.setSelectedId (1, juce::dontSendNotification);

    keyBox.addItem (juce::String::fromUTF8 ("Toutes tonalités"), 1);
    keyBox.addItemList (NameAnalysis::keys(), 2);
    keyBox.setSelectedId (1, juce::dontSendNotification);

    for (auto* box : { &categoryBox, &kindBox, &keyBox })
        box->onChange = [this] { refresh(); };

    for (auto* e : { &bpmMin, &bpmMax })
    {
        e->setInputRestrictions (3, "0123456789");
        e->setJustification (juce::Justification::centred);
        e->onTextChange = [this] { refresh(); };
    }
    bpmMin.setTextToShowWhenEmpty ("min", theme::textDim);
    bpmMax.setTextToShowWhenEmpty ("max", theme::textDim);

    favouritesButton.onClick = [this] { refresh(); };
    rescanButton.onClick = [this] { ctx.index.rescan(); refresh(); };

    styleLabel (status);
    styleLabel (bpmLabel);

    auto& header = table.getHeader();
    using F = juce::TableHeaderComponent::ColumnPropertyFlags;
    header.addColumn (juce::String::fromUTF8 ("★"), 1, 32, 32, 32, F::notResizableOrSortable);
    header.addColumn ("Nom", 2, 330, 120, 900);
    header.addColumn (juce::String::fromUTF8 ("Catégorie"), 3, 100);
    header.addColumn ("BPM", 4, 60);
    header.addColumn (juce::String::fromUTF8 ("Tonalité"), 5, 80);
    header.addColumn (juce::String::fromUTF8 ("Durée"), 6, 70);
    header.addColumn ("Dossier", 7, 200);
    header.addColumn ("Source", 8, 90);
    table.setRowHeight (26);
    table.setMultipleSelectionEnabled (true);
    table.setColour (juce::ListBox::outlineColourId, theme::edge);
    table.setOutlineThickness (1);

    for (auto* comp : std::initializer_list<juce::Component*> { &searchBox, &categoryBox, &kindBox, &keyBox, &bpmLabel,
                                                                &bpmMin, &bpmMax, &favouritesButton, &rescanButton,
                                                                &status, &table })
        addAndMakeVisible (comp);

    ctx.index.addChangeListener (this);
    setWantsKeyboardFocus (true);
    refresh();
    startTimer (500);
}

LibraryPanel::~LibraryPanel()
{
    ctx.index.removeChangeListener (this);
}

void LibraryPanel::refresh()
{
    SearchQuery q;
    q.text = searchBox.getText();
    q.category = categoryBox.getSelectedId() > 1 ? categoryBox.getText() : juce::String();
    q.key = keyBox.getSelectedId() > 1 ? keyBox.getText() : juce::String();
    q.kind = kindBox.getSelectedId() - 1;
    q.bpmMin = bpmMin.getText().getIntValue();
    q.bpmMax = bpmMax.getText().getIntValue();
    q.favouritesOnly = favouritesButton.getToggleState();

    rows = ctx.index.search (q);
    if (const int col = table.getHeader().getSortColumnId(); col > 1)
        sortOrderChanged (col, table.getHeader().isSortedForwards());

    table.updateContent();
    table.repaint();

    juce::String text = juce::String ((int) rows.size()) + " / " + juce::String (ctx.index.getNumSamples()) + " samples";
    if (ctx.index.isScanning())
        text << juce::String::fromUTF8 ("   ·   analyse des dossiers en cours…");
    else if (ctx.index.getFolders().isEmpty())
        text << juce::String::fromUTF8 ("   ·   ajoute tes dossiers de samples dans Réglages");
    text << juce::String::fromUTF8 ("   ·   glisse un son vers Cubase · Espace = lecture/arrêt");
    status.setText (text, juce::dontSendNotification);
}

void LibraryPanel::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refreshPending = true;   // regroupé par le timer pour ne pas rafraîchir 50 fois par seconde
}

void LibraryPanel::timerCallback()
{
    if (refreshPending || ctx.index.isScanning())
    {
        refreshPending = false;
        refresh();
    }
}

int LibraryPanel::getNumRows() { return (int) rows.size(); }

void LibraryPanel::paintRowBackground (juce::Graphics& g, int row, int w, int h, bool selected)
{
    drawRow (g, row, w, h, selected);
}

juce::String LibraryPanel::formatDuration (double d) const
{
    if (d <= 0.0) return "-";
    if (d < 60.0) return juce::String (d, d < 10.0 ? 2 : 1) + " s";
    return juce::String ((int) d / 60) + ":" + juce::String ((int) d % 60).paddedLeft ('0', 2);
}

void LibraryPanel::paintCell (juce::Graphics& g, int row, int col, int w, int h, bool)
{
    if (row < 0 || row >= (int) rows.size())
        return;
    const auto& s = rows[(size_t) row];

    switch (col)
    {
        case 1:
        {
            const bool fav = ctx.index.isFavourite (s.path);
            drawCellText (g, fav ? juce::String::fromUTF8 ("★") : juce::String::fromUTF8 ("☆"), w, h,
                          fav ? theme::accent : theme::textDim.withAlpha (0.5f), juce::Justification::centred);
            break;
        }
        case 2: drawCellText (g, s.name, w, h, theme::text); break;
        case 3: drawCellText (g, s.category, w, h, theme::textDim); break;
        case 4: drawCellText (g, s.bpm > 0 ? juce::String (s.bpm) : juce::String(), w, h, theme::textDim); break;
        case 5: drawCellText (g, s.key, w, h, theme::textDim); break;
        case 6: drawCellText (g, formatDuration (s.duration), w, h, theme::textDim); break;
        case 7: drawCellText (g, s.folder, w, h, theme::textDim); break;
        case 8: drawCellText (g, s.source, w, h, theme::textDim); break;
        default: break;
    }
}

void LibraryPanel::cellClicked (int row, int col, const juce::MouseEvent& e)
{
    if (row < 0 || row >= (int) rows.size())
        return;
    const auto path = rows[(size_t) row].path;

    if (col == 1)
    {
        ctx.index.setFavourite (path, ! ctx.index.isFavourite (path));
        table.repaintRow (row);
        return;
    }

    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu menu;
        menu.addItem (1, juce::String::fromUTF8 ("Ouvrir le dossier dans l'Explorateur"));
        menu.addItem (2, ctx.index.isFavourite (path) ? juce::String::fromUTF8 ("Retirer des favoris")
                                                      : juce::String::fromUTF8 ("Ajouter aux favoris"));
        menu.showMenuAsync (juce::PopupMenu::Options(), [this, path, row] (int result)
        {
            if (result == 1) juce::File (path).revealToUser();
            if (result == 2) { ctx.index.setFavourite (path, ! ctx.index.isFavourite (path)); table.repaintRow (row); }
        });
    }
}

void LibraryPanel::cellDoubleClicked (int row, int, const juce::MouseEvent&)
{
    playRow (row);
}

void LibraryPanel::selectedRowsChanged (int lastRowSelected)
{
    if (ctx.player.autoPlay() && lastRowSelected >= 0)
        playRow (lastRowSelected);
}

void LibraryPanel::playRow (int row)
{
    if (row >= 0 && row < (int) rows.size())
    {
        const auto& s = rows[(size_t) row];
        juce::String title = s.name;
        if (s.bpm > 0)          title << "   " << s.bpm << " BPM";
        if (s.key.isNotEmpty()) title << "   " << s.key;
        ctx.player.play (juce::File (s.path), title);
    }
}

void LibraryPanel::sortOrderChanged (int columnId, bool forwards)
{
    auto cmp = [columnId] (const SampleInfo& a, const SampleInfo& b)
    {
        switch (columnId)
        {
            case 3: return a.category.compareNatural (b.category) < 0;
            case 4: return a.bpm < b.bpm;
            case 5: return a.key.compare (b.key) < 0;
            case 6: return a.duration < b.duration;
            case 7: return a.folder.compareNatural (b.folder) < 0;
            case 8: return a.source.compare (b.source) < 0;
            default: return a.name.compareNatural (b.name) < 0;
        }
    };
    if (forwards) std::stable_sort (rows.begin(), rows.end(), cmp);
    else          std::stable_sort (rows.rbegin(), rows.rend(), cmp);
    table.updateContent();
    table.repaint();
}

juce::var LibraryPanel::getDragSourceDescription (const juce::SparseSet<int>& selectedRows)
{
    // La fenêtre principale transforme cette liste en vrai glisser-déposer de fichiers vers Cubase
    juce::Array<juce::var> paths;
    for (int i = 0; i < selectedRows.size(); ++i)
    {
        const int r = selectedRows[i];
        if (r >= 0 && r < (int) rows.size())
            paths.add (rows[(size_t) r].path);
    }
    return paths;
}

bool LibraryPanel::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey && ! searchBox.hasKeyboardFocus (false))
    {
        ctx.player.togglePlay();
        return true;
    }
    return false;
}

void LibraryPanel::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);
}

void LibraryPanel::resized()
{
    auto area = getLocalBounds().reduced (12);
    auto top = area.removeFromTop (32);
    rescanButton.setBounds (top.removeFromRight (100));
    top.removeFromRight (8);
    favouritesButton.setBounds (top.removeFromRight (84));
    top.removeFromRight (8);
    bpmMax.setBounds (top.removeFromRight (46));
    top.removeFromRight (4);
    bpmMin.setBounds (top.removeFromRight (46));
    bpmLabel.setBounds (top.removeFromRight (38));
    top.removeFromRight (8);
    keyBox.setBounds (top.removeFromRight (140));
    top.removeFromRight (8);
    kindBox.setBounds (top.removeFromRight (110));
    top.removeFromRight (8);
    categoryBox.setBounds (top.removeFromRight (160));
    top.removeFromRight (8);
    searchBox.setBounds (top);

    area.removeFromTop (6);
    status.setBounds (area.removeFromBottom (22));
    area.removeFromBottom (4);
    table.setBounds (area);
}

//==============================================================================
// Freesound
//==============================================================================
FreesoundPanel::FreesoundPanel (AppContext& c) : ctx (c)
{
    searchBox.setTextToShowWhenEmpty (juce::String::fromUTF8 ("Rechercher sur Freesound : cello drone, piano felt, riser…"), theme::textDim);
    searchBox.onReturnKey = [this] { runSearch (1); };
    searchButton.onClick = [this] { runSearch (1); };
    prevButton.onClick = [this] { runSearch (juce::jmax (1, lastQuery.page - 1)); };
    nextButton.onClick = [this] { runSearch (lastQuery.page + 1); };

    licenceBox.addItemList ({ "CC0 seulement (aucune condition)",
                              juce::String::fromUTF8 ("Utilisables dans ma musique (CC0 + CC-BY)"),
                              "Toutes les licences" }, 1);
    licenceBox.setSelectedId (2, juce::dontSendNotification);
    durationBox.addItemList ({ juce::String::fromUTF8 ("Toutes durées"), "< 2 s (one-shots)", "< 10 s", "< 30 s", "< 2 min" }, 1);
    durationBox.setSelectedId (1, juce::dontSendNotification);
    sortBox.addItemList ({ "Pertinence", juce::String::fromUTF8 ("Plus téléchargés"), juce::String::fromUTF8 ("Mieux notés"), juce::String::fromUTF8 ("Plus récents") }, 1);
    sortBox.setSelectedId (1, juce::dontSendNotification);

    downloadButton.onClick = [this] { downloadSelected(); };
    openPageButton.onClick = [this] { if (auto* s = selected()) juce::URL (s->pageUrl).launchInDefaultBrowser(); };

    styleLabel (status);
    styleLabel (info, false);
    info.setJustificationType (juce::Justification::topLeft);
    info.setMinimumHorizontalScale (1.0f);

    auto& header = table.getHeader();
    using F = juce::TableHeaderComponent::ColumnPropertyFlags;
    const int columnFlags = F::visible | F::resizable;
    header.addColumn ("Nom", 1, 330, 120, 900, columnFlags);
    header.addColumn ("Auteur", 2, 130, 60, 400, columnFlags);
    header.addColumn ("Licence", 3, 90, 60, 200, columnFlags);
    header.addColumn (juce::String::fromUTF8 ("Durée"), 4, 70, 50, 120, columnFlags);
    header.addColumn ("BPM", 5, 55, 40, 100, columnFlags);
    header.addColumn (juce::String::fromUTF8 ("Tonalité"), 6, 90, 50, 160, columnFlags);
    header.addColumn ("Tags", 7, 300, 80, 900, columnFlags);
    table.setRowHeight (26);
    table.setColour (juce::ListBox::outlineColourId, theme::edge);
    table.setOutlineThickness (1);

    for (auto* comp : std::initializer_list<juce::Component*> { &searchBox, &searchButton, &licenceBox, &durationBox, &sortBox,
                                                                &prevButton, &nextButton, &downloadButton, &openPageButton,
                                                                &status, &info, &table })
        addAndMakeVisible (comp);

    status.setText (juce::String::fromUTF8 ("Sons gratuits et légaux de freesound.org. Les CC-BY demandent de citer l'auteur : "
                                            "les crédits sont enregistrés dans CREDITS.txt à chaque téléchargement."),
                    juce::dontSendNotification);
    downloadButton.setEnabled (false);
    openPageButton.setEnabled (false);
    prevButton.setEnabled (false);
    nextButton.setEnabled (false);
}

void FreesoundPanel::runSearch (int page)
{
    FreesoundQuery q;
    q.text = searchBox.getText().trim();
    q.licenceMode = licenceBox.getSelectedId() - 1;
    static const double durations[] = { 0.0, 2.0, 10.0, 30.0, 120.0 };
    q.maxDuration = durations[juce::jlimit (0, 4, durationBox.getSelectedId() - 1)];
    q.sort = sortBox.getSelectedId() - 1;
    q.page = page;
    lastQuery = q;

    status.setText (juce::String::fromUTF8 ("Recherche…"), juce::dontSendNotification);
    const int ticket = ++pending;

    ctx.freesound.search (q, [safe = safeThis, ticket] (FreesoundPage result)
    {
        if (safe == nullptr || ticket != safe->pending)
            return;   // une recherche plus récente est partie entre-temps

        auto& self = *safe;
        if (result.error.isNotEmpty())
        {
            self.status.setText (result.error, juce::dontSendNotification);
            return;
        }
        self.results = std::move (result.sounds);
        self.hasNextPage = result.hasNext;
        self.table.deselectAllRows();
        self.table.updateContent();
        self.table.repaint();
        self.prevButton.setEnabled (self.lastQuery.page > 1);
        self.nextButton.setEnabled (self.hasNextPage);
        self.status.setText (juce::String (result.total) + juce::String::fromUTF8 (" sons trouvés · page ")
                             + juce::String (self.lastQuery.page)
                             + juce::String::fromUTF8 (" · clique pour écouter, double-clic pour télécharger"),
                             juce::dontSendNotification);
    });
}

const FreesoundSound* FreesoundPanel::selected() const
{
    const int r = table.getSelectedRow();
    return (r >= 0 && r < (int) results.size()) ? &results[(size_t) r] : nullptr;
}

int FreesoundPanel::getNumRows() { return (int) results.size(); }

void FreesoundPanel::paintRowBackground (juce::Graphics& g, int row, int w, int h, bool selectedRow)
{
    drawRow (g, row, w, h, selectedRow);
}

void FreesoundPanel::paintCell (juce::Graphics& g, int row, int col, int w, int h, bool)
{
    if (row < 0 || row >= (int) results.size())
        return;
    const auto& s = results[(size_t) row];

    switch (col)
    {
        case 1: drawCellText (g, s.name, w, h, theme::text); break;
        case 2: drawCellText (g, s.username, w, h, theme::textDim); break;
        case 3: drawCellText (g, s.licence, w, h, s.licence == "CC0" ? theme::good
                                                    : (s.commercialOk ? theme::accent : theme::warn)); break;
        case 4: drawCellText (g, s.duration < 60.0 ? juce::String (s.duration, 1) + " s"
                                                   : juce::String ((int) s.duration / 60) + ":" + juce::String ((int) s.duration % 60).paddedLeft ('0', 2),
                              w, h, theme::textDim); break;
        case 5: drawCellText (g, s.bpm > 0 ? juce::String (s.bpm) : juce::String(), w, h, theme::textDim); break;
        case 6: drawCellText (g, s.tonality, w, h, theme::textDim); break;
        case 7: drawCellText (g, s.tags, w, h, theme::textDim); break;
        default: break;
    }
}

void FreesoundPanel::selectedRowsChanged (int)
{
    const auto* s = selected();
    downloadButton.setEnabled (s != nullptr);
    openPageButton.setEnabled (s != nullptr);
    if (s == nullptr)
    {
        info.setText ({}, juce::dontSendNotification);
        return;
    }

    juce::String text = s->name + juce::String::fromUTF8 ("  —  par ") + s->username + "  —  " + s->licence;
    if (s->licence == "CC0")            text << juce::String::fromUTF8 (" : libre, aucune condition.");
    else if (s->licence == "CC-BY")     text << juce::String::fromUTF8 (" : libre, à condition de citer l'auteur (voir CREDITS.txt).");
    else if (s->licence == "CC-BY-NC")  text << juce::String::fromUTF8 (" : PAS d'usage commercial, donc pas dans une musique vendue ou éditée.");
    else                                text << juce::String::fromUTF8 (" : vérifie la licence sur la page du son.");
    text << "\n" << (ctx.freesound.hasOriginalAccess()
                        ? juce::String::fromUTF8 ("Téléchargement : fichier original (") + s->type + ")"
                        : juce::String::fromUTF8 ("Téléchargement : aperçu MP3 haute qualité. Connecte-toi dans Réglages pour les fichiers originaux."));
    info.setText (text, juce::dontSendNotification);

    if (ctx.player.autoPlay())
    {
        const auto sound = *s;
        ctx.freesound.fetchPreview (sound, [safe = safeThis, sound] (juce::File file)
        {
            if (safe == nullptr) return;
            if (file.existsAsFile())
                safe->ctx.player.play (file, sound.name + juce::String::fromUTF8 ("  —  aperçu Freesound"));
            else
                safe->status.setText (juce::String::fromUTF8 ("Aperçu indisponible pour ce son."), juce::dontSendNotification);
        });
    }
}

void FreesoundPanel::cellDoubleClicked (int, int, const juce::MouseEvent&)
{
    downloadSelected();
}

void FreesoundPanel::downloadSelected()
{
    const auto* s = selected();
    if (s == nullptr)
        return;

    const auto sound = *s;
    status.setText (juce::String::fromUTF8 ("Téléchargement de « ") + sound.name + juce::String::fromUTF8 (" »…"),
                    juce::dontSendNotification);

    ctx.freesound.download (sound, ctx.downloadFolder(), [safe = safeThis] (juce::File file, juce::String error)
    {
        if (safe == nullptr) return;
        if (file.existsAsFile())
        {
            safe->ctx.index.addFile (file, "Freesound");
            safe->status.setText (juce::String::fromUTF8 ("Enregistré : ") + file.getFullPathName()
                                  + juce::String::fromUTF8 ("  ·  ajouté à ta Bibliothèque, prêt à glisser dans Cubase"),
                                  juce::dontSendNotification);
        }
        else
            safe->status.setText (error, juce::dontSendNotification);
    });
}

void FreesoundPanel::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);
}

void FreesoundPanel::resized()
{
    auto area = getLocalBounds().reduced (12);
    auto top = area.removeFromTop (32);
    nextButton.setBounds (top.removeFromRight (32));
    top.removeFromRight (4);
    prevButton.setBounds (top.removeFromRight (32));
    top.removeFromRight (8);
    sortBox.setBounds (top.removeFromRight (140));
    top.removeFromRight (8);
    durationBox.setBounds (top.removeFromRight (140));
    top.removeFromRight (8);
    licenceBox.setBounds (top.removeFromRight (290));
    top.removeFromRight (8);
    searchButton.setBounds (top.removeFromRight (110));
    top.removeFromRight (8);
    searchBox.setBounds (top);

    area.removeFromTop (6);
    status.setBounds (area.removeFromBottom (22));
    area.removeFromBottom (4);
    auto bottom = area.removeFromBottom (46);
    auto buttons = bottom.removeFromRight (310);
    downloadButton.setBounds (buttons.removeFromLeft (140).withSizeKeepingCentre (140, 32));
    buttons.removeFromLeft (10);
    openPageButton.setBounds (buttons.withSizeKeepingCentre (buttons.getWidth(), 32));
    info.setBounds (bottom);
    area.removeFromBottom (6);
    table.setBounds (area);
}

//==============================================================================
// Réglages
//==============================================================================
SettingsPanel::SettingsPanel (AppContext& c) : ctx (c)
{
    auto setupEditor = [this] (juce::Label& label, const juce::String& name, juce::TextEditor& editor, const juce::String& value)
    {
        label.setText (name, juce::dontSendNotification);
        styleLabel (label);
        editor.setText (value, juce::dontSendNotification);
        editor.onTextChange = [this]
        {
            ctx.freesound.apiKey = apiKeyEditor.getText().trim();
            ctx.freesound.clientId = clientIdEditor.getText().trim();
            ctx.freesound.redirectUri = redirectEditor.getText().trim();
            ctx.saveFreesoundSettings();
        };
        addAndMakeVisible (label);
        addAndMakeVisible (editor);
    };

    setupEditor (apiKeyLabel, juce::String::fromUTF8 ("Clé d'API (« Client secret/Api key »)"), apiKeyEditor, ctx.freesound.apiKey);
    setupEditor (clientIdLabel, "Client ID (pour les fichiers originaux)", clientIdEditor, ctx.freesound.clientId);
    setupEditor (redirectLabel, juce::String::fromUTF8 ("Adresse de redirection (donnée par Freesound)"), redirectEditor, ctx.freesound.redirectUri);
    apiKeyEditor.setPasswordCharacter (juce::juce_wchar (0x2022));

    codeLabel.setText (juce::String::fromUTF8 ("Code affiché par Freesound après autorisation :"), juce::dontSendNotification);
    styleLabel (codeLabel);
    codeEditor.onReturnKey = [this] { validateButton.triggerClick(); };
    styleLabel (connectionStatus, false);

    connectButton.onClick = [this]
    {
        if (ctx.freesound.clientId.isEmpty())
        {
            connectionStatus.setText (juce::String::fromUTF8 ("Renseigne d'abord le Client ID."), juce::dontSendNotification);
            return;
        }
        ctx.freesound.beginAuthorisation().launchInDefaultBrowser();
        connectionStatus.setText (juce::String::fromUTF8 ("Autorise l'appli dans ton navigateur, puis colle le code ici."),
                                  juce::dontSendNotification);
        codeEditor.grabKeyboardFocus();
    };
    validateButton.onClick = [this]
    {
        connectionStatus.setText (juce::String::fromUTF8 ("Vérification…"), juce::dontSendNotification);
        ctx.freesound.finishAuthorisation (codeEditor.getText(), [safe = safeThis] (bool ok, juce::String message)
        {
            if (safe == nullptr) return;
            if (ok) safe->codeEditor.clear();
            safe->ctx.saveFreesoundSettings();
            safe->refreshConnectionState();
            safe->connectionStatus.setText (message, juce::dontSendNotification);
        });
    };
    disconnectButton.onClick = [this] { ctx.freesound.disconnect(); };

    for (auto* comp : std::initializer_list<juce::Component*> { &applyLink, &codeLabel, &codeEditor, &connectButton, &validateButton,
                                                                &disconnectButton, &connectionStatus, &folderList, &addFolderButton,
                                                                &removeFolderButton, &rescanButton, &downloadFolderButton,
                                                                &downloadFolderLabel, &audioButton })
        addAndMakeVisible (comp);

    applyLink.setFont (juce::FontOptions (13.5f), false, juce::Justification::centredLeft);

    folderList.setRowHeight (24);
    folderList.setColour (juce::ListBox::outlineColourId, theme::edge);
    folderList.setOutlineThickness (1);
    addFolderButton.onClick = [this] { addFolder(); };
    removeFolderButton.onClick = [this]
    {
        auto folders = ctx.index.getFolders();
        const int r = folderList.getSelectedRow();
        if (r >= 0 && r < folders.size())
        {
            folders.remove (r);
            ctx.index.setFolders (folders);
            folderList.updateContent();
            ctx.index.rescan();
        }
    };
    rescanButton.onClick = [this] { ctx.index.rescan(); };
    downloadFolderButton.onClick = [this] { chooseDownloadFolder(); };
    audioButton.onClick = [this] { showAudioSettings(); };
    styleLabel (downloadFolderLabel, false);
    downloadFolderLabel.setText (juce::String::fromUTF8 ("Téléchargements : ") + ctx.downloadFolder().getFullPathName(), juce::dontSendNotification);

    refreshConnectionState();
}

void SettingsPanel::refreshConnectionState()
{
    const bool connected = ctx.freesound.hasOriginalAccess();
    disconnectButton.setEnabled (connected);
    if (connected)
        connectionStatus.setText (juce::String::fromUTF8 ("Connecté : téléchargements en fichiers originaux."), juce::dontSendNotification);
    else if (connectionStatus.getText().isEmpty() || connectionStatus.getText().startsWith ("Connect"))
        connectionStatus.setText (juce::String::fromUTF8 ("Non connecté : téléchargements en aperçu MP3 haute qualité."),
                                  juce::dontSendNotification);
}

int SettingsPanel::getNumRows() { return ctx.index.getFolders().size(); }

void SettingsPanel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    drawRow (g, row, w, h, selected);
    drawCellText (g, ctx.index.getFolders()[row], w, h, theme::text);
}

void SettingsPanel::addFolder()
{
    chooser = std::make_unique<juce::FileChooser> (juce::String::fromUTF8 ("Choisis un dossier de samples"),
                                                   juce::File::getSpecialLocation (juce::File::userMusicDirectory));
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [safe = safeThis] (const juce::FileChooser& fc)
    {
        if (safe == nullptr || fc.getResult() == juce::File())
            return;
        auto folders = safe->ctx.index.getFolders();
        folders.addIfNotAlreadyThere (fc.getResult().getFullPathName());
        safe->ctx.index.setFolders (folders);
        safe->folderList.updateContent();
        safe->ctx.index.rescan();
    });
}

void SettingsPanel::chooseDownloadFolder()
{
    chooser = std::make_unique<juce::FileChooser> (juce::String::fromUTF8 ("Dossier des téléchargements Freesound"),
                                                   ctx.downloadFolder());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [safe = safeThis] (const juce::FileChooser& fc)
    {
        if (safe == nullptr || fc.getResult() == juce::File())
            return;
        const auto dir = fc.getResult();
        safe->ctx.settings.setValue ("downloadFolder", dir.getFullPathName());
        safe->ctx.settings.saveIfNeeded();
        safe->downloadFolderLabel.setText (juce::String::fromUTF8 ("Téléchargements : ") + dir.getFullPathName(), juce::dontSendNotification);

        auto folders = safe->ctx.index.getFolders();
        folders.addIfNotAlreadyThere (dir.getFullPathName());
        safe->ctx.index.setFolders (folders);
        safe->folderList.updateContent();
    });
}

void SettingsPanel::showAudioSettings()
{
    auto* selector = new juce::AudioDeviceSelectorComponent (ctx.deviceManager, 0, 0, 2, 2, false, false, true, false);
    selector->setSize (520, 360);
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (selector);
    options.dialogTitle = "Sortie audio";
    options.dialogBackgroundColour = theme::panel;
    options.useNativeTitleBar = true;
    options.resizable = false;
    options.launchAsync();
}

void SettingsPanel::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);
    for (auto [r, title] : { std::pair { freesoundArea, juce::String ("FREESOUND") },
                             std::pair { foldersArea, juce::String::fromUTF8 ("DOSSIERS DE LA BIBLIOTHÈQUE") } })
    {
        g.setColour (theme::panel);
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
        g.setColour (theme::edge);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 8.0f, 1.0f);
        g.setColour (theme::textDim);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (title, r.reduced (14, 8).removeFromTop (16), juce::Justification::centredLeft);
    }
}

void SettingsPanel::resized()
{
    auto area = getLocalBounds().reduced (12);
    freesoundArea = area.removeFromLeft (area.getWidth() / 2 - 6);
    area.removeFromLeft (12);
    foldersArea = area;

    auto f = freesoundArea.reduced (14).withTrimmedTop (22);
    applyLink.setBounds (f.removeFromTop (24));
    f.removeFromTop (8);
    for (auto [label, editor] : { std::pair { &apiKeyLabel, &apiKeyEditor }, std::pair { &clientIdLabel, &clientIdEditor },
                                  std::pair { &redirectLabel, &redirectEditor } })
    {
        label->setBounds (f.removeFromTop (20));
        editor->setBounds (f.removeFromTop (28));
        f.removeFromTop (10);
    }
    connectButton.setBounds (f.removeFromTop (30).removeFromLeft (290));
    f.removeFromTop (10);
    codeLabel.setBounds (f.removeFromTop (20));
    auto codeRow = f.removeFromTop (28);
    validateButton.setBounds (codeRow.removeFromRight (130));
    codeRow.removeFromRight (8);
    codeEditor.setBounds (codeRow);
    f.removeFromTop (10);
    connectionStatus.setBounds (f.removeFromTop (40));
    disconnectButton.setBounds (f.removeFromTop (28).removeFromLeft (150));

    auto d = foldersArea.reduced (14).withTrimmedTop (22);
    auto bottom = d.removeFromBottom (30);
    audioButton.setBounds (bottom.removeFromRight (130));
    d.removeFromBottom (14);
    auto dl = d.removeFromBottom (30);
    downloadFolderButton.setBounds (dl.removeFromRight (100));
    dl.removeFromRight (8);
    downloadFolderLabel.setBounds (dl);
    auto dlTitle = d.removeFromBottom (20);
    d.removeFromBottom (4);
    juce::ignoreUnused (dlTitle);
    auto buttons = d.removeFromBottom (30);
    addFolderButton.setBounds (buttons.removeFromLeft (170));
    buttons.removeFromLeft (8);
    removeFolderButton.setBounds (buttons.removeFromLeft (90));
    buttons.removeFromLeft (8);
    rescanButton.setBounds (buttons.removeFromLeft (100));
    d.removeFromBottom (10);
    folderList.setBounds (d);
}

} // namespace rs
