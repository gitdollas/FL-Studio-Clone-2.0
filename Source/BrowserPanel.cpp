#include "BrowserPanel.h"
#include "Theme.h"

namespace
{
constexpr int folderHeaderH = 26;
constexpr int crumbH = 20;
constexpr int folderRowH = 24;
constexpr int contentRowH = 22;

#ifndef FLCLONE_PACKS_PATH
 #define FLCLONE_PACKS_PATH "~/Packs"
#endif

bool runTool (const juce::StringArray& args, int timeoutMs = 4000)
{
    juce::ChildProcess p;

    if (! p.start (args))
        return false;

    if (! p.waitForProcessToFinish (timeoutMs))
    {
        p.kill();
        return false;
    }

    return p.getExitCode() == 0;
}

void drawX (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    g.setColour (c);
    const float inset = r.getWidth() * 0.3f;
    g.drawLine ({ r.getX() + inset, r.getY() + inset, r.getRight() - inset, r.getBottom() - inset }, 1.6f);
    g.drawLine ({ r.getRight() - inset, r.getY() + inset, r.getX() + inset, r.getBottom() - inset }, 1.6f);
}

void drawOpenIcon (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    g.setColour (c);
    const float fw = r.getWidth() * 0.60f;

    juce::Path folder;
    folder.addRoundedRectangle (r.getX(), r.getY() + r.getHeight() * 0.28f, fw,
                                r.getHeight() * 0.52f, 1.5f);
    g.fillPath (folder);
    g.fillRect (r.getX(), r.getY() + r.getHeight() * 0.20f, fw * 0.45f, r.getHeight() * 0.14f);

    const float cy = r.getCentreY();
    const float ax = r.getX() + fw * 0.75f;

    g.drawLine ({ ax, cy, r.getRight() - 2.0f, cy }, 1.5f);
    g.drawLine ({ r.getRight() - 6.0f, cy - 3.0f, r.getRight() - 2.0f, cy }, 1.5f);
    g.drawLine ({ r.getRight() - 6.0f, cy + 3.0f, r.getRight() - 2.0f, cy }, 1.5f);
}
}

//==============================================================================
class BrowserPanel::FolderHeader : public juce::Component
{
public:
    explicit FolderHeader (BrowserPanel& p) : owner (p)
    {
        rebuildPlusShape();
        addAndMakeVisible (plus);
        plus.onClick = [this] { owner.showPlusMenu(); };
    }

    void rebuildPlusShape()
    {
        auto shape = juce::Path();
        shape.addLineSegment ({ -5.0f, 0.0f, 5.0f, 0.0f }, 2.0f);
        shape.addLineSegment ({ 0.0f, -5.0f, 0.0f, 5.0f }, 2.0f);
        plus.setShape (shape, false, false, false);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (fltheme::sectionHead);
        g.setColour (fltheme::accent);
        g.fillRect (0, 0, 3, getHeight());

        g.setColour (fltheme::rowText);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.drawText ("FOLDERS", 10, 0, getWidth() - 50, getHeight(), juce::Justification::centredLeft);
    }

    void resized() override
    {
        plus.setBounds (getWidth() - 26, (getHeight() - 18) / 2, 18, 18);
    }

private:
    BrowserPanel& owner;
    juce::ShapeButton plus { "+",
                             fltheme::accent,
                             fltheme::accentBright,
                             fltheme::accentDim };
};

//==============================================================================
class BrowserPanel::FolderRow : public juce::Component
{
public:
    FolderRow (BrowserPanel& p, int i) : panel (p), index (i) {}

    void paint (juce::Graphics& g) override
    {
        const bool selected = (panel.selectedRoot == index);
        g.fillAll (selected ? fltheme::selRowBg : juce::Colour (0x00000000));

        if (hovered && ! selected)
        {
            g.setColour (juce::Colour (0x14ffffff));
            g.fillRect (getLocalBounds().toFloat());
        }

        if (selected)
        {
            g.setColour (fltheme::accent);
            g.fillRect (0, 0, 3, getHeight());
        }

        auto textArea = getLocalBounds().toFloat().withLeft (14.0f).withRight (getWidth() - 46.0f);

        const auto& root = panel.currentRoots[(size_t) index];
        const bool missing = ! root.dir.isDirectory();

        g.setColour (missing ? fltheme::dimText : fltheme::rowText);
        g.setFont (juce::FontOptions (13.5f));
        auto name = root.name;

        if (missing)
            name += "  (missing)";

        g.drawText (name, (int) textArea.getX(), 0, (int) textArea.getWidth(), getHeight(),
                    juce::Justification::centredLeft);

        if (hovered)
        {
            drawOpenIcon (g, openRect().toFloat(), fltheme::accentBright);
            drawX (g, xRect().toFloat(), fltheme::accentBright);
        }
    }

    void updateIndex (int i) { index = i; }

    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hovered = false; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            panel.showFolderMenu (index);
            return;
        }

        const auto pos = e.getPosition().toFloat();

        if (xRect().contains (pos))
        {
            panel.removeRoot (index);
            return;
        }

        if (openRect().contains (pos))
        {
            panel.revealInFileManager (panel.currentRoots[(size_t) index].dir);
            return;
        }

        panel.showRoot (index);
    }

private:
    juce::Rectangle<float> openRect() const
    {
        return { (float) getWidth() - 44.0f, 4.0f, 16.0f, (float) getHeight() - 8.0f };
    }

    juce::Rectangle<float> xRect() const
    {
        return { (float) getWidth() - 22.0f, 4.0f, 16.0f, (float) getHeight() - 8.0f };
    }

    BrowserPanel& panel;
    int index;
    bool hovered = false;
};

//==============================================================================
class BrowserPanel::FolderListModel : public juce::ListBoxModel
{
public:
    explicit FolderListModel (BrowserPanel& p) : owner (p) {}

    int getNumRows() override { return (int) owner.currentRoots.size(); }

    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override {}

    juce::Component* refreshComponentForRow (int row, bool, juce::Component* existing) override
    {
        if (row >= getNumRows())
        {
            delete existing;
            return nullptr;
        }

        if (auto* r = dynamic_cast<FolderRow*> (existing))
        {
            r->updateIndex (row);
            r->repaint();
            return r;
        }

        delete existing;
        return new FolderRow (owner, row);
    }

    BrowserPanel& owner;
};

//==============================================================================
class BrowserPanel::ContentListModel : public juce::ListBoxModel
{
public:
    explicit ContentListModel (BrowserPanel& p) : owner (p) {}

    int getNumRows() override { return (int) owner.entries.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool) override
    {
        if (row < 0 || row >= (int) owner.entries.size())
            return;

        const auto& e = owner.entries[(size_t) row];
        auto b = juce::Rectangle<int> (0, 0, w, h);

        if (! e.isDir && e.file == owner.selectedFile)
        {
            g.setColour (fltheme::selRowBg);
            g.fillRect (b);

            g.setColour (fltheme::accent);
            g.fillRect (0, 0, 3, h);
        }

        g.setFont (juce::FontOptions (13.0f));
        const float indent = 6.0f + (float) e.depth * 14.0f;
        float tx = indent;

        if (e.isDir)
        {
            g.setColour (fltheme::dimText);
            juce::Path arrow;

            if (e.expanded)
                arrow.addTriangle (tx, h * 0.36f, tx + 8.0f, h * 0.36f, tx + 4.0f, h * 0.64f);
            else
                arrow.addTriangle (tx + 1.5f, h * 0.28f, tx + 7.0f, h * 0.5f, tx + 1.5f, h * 0.72f);

            g.fillPath (arrow);
            tx += 12.0f;

            g.setColour (fltheme::accentBright);
            juce::Path folder;
            folder.addRoundedRectangle (tx, h * 0.32f, 9.0f, 7.0f, 1.5f);
            g.fillPath (folder);
            g.fillRect (tx, h * 0.26f, 4.5f, 2.5f);
            tx += 15.0f;

            g.setColour (fltheme::rowText);
            g.drawText (e.file.getFileName(), (int) tx, 0,
                        juce::jmax (30, w - (int) tx - 44), h,
                        juce::Justification::centredLeft);

            if (e.itemCount >= 0)
            {
                g.setColour (fltheme::dimText);
                g.drawText (juce::String (e.itemCount), w - 44, 0, 38, h,
                            juce::Justification::centredRight);
            }

            return;
        }

        g.setColour (e.file == owner.selectedFile ? juce::Colours::white : fltheme::rowText);
        g.drawText (e.file.getFileName(), (int) tx + 8, 0, w - (int) tx - 8, h,
                    juce::Justification::centredLeft);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent& e) override
    {
        if (row < 0 || row >= (int) owner.entries.size())
            return;

        const auto& en = owner.entries[(size_t) row];

        if (en.isDir && ! e.mods.isPopupMenu())
            owner.toggleExpandDir (row);
    }

    void selectedRowsChanged (int lastRowSelected) override
    {
        owner.selectionChangedInContent (lastRowSelected);
    }

    juce::var getDragSourceDescription (const juce::SparseSet<int>& rows) override
    {
        if (rows.isEmpty())
            return {};

        const int row = rows[0];

        if (row < 0 || row >= (int) owner.entries.size())
            return {};

        const auto& e = owner.entries[(size_t) row];
        return (e.isDir || e.isUp) ? juce::var() : juce::var ("flclone-browser-file");
    }

    BrowserPanel& owner;
};

//==============================================================================
BrowserPanel::BrowserPanel (AudioEngine& engineIn, std::function<void (const juce::String&)> statusCb)
    : engine (engineIn), onStatus (std::move (statusCb))
{
    folderHeader = std::make_unique<FolderHeader> (*this);
    addAndMakeVisible (folderHeader.get());

    folderModel = std::make_unique<FolderListModel> (*this);
    folderList.setModel (folderModel.get());
    folderList.setRowHeight (folderRowH);
    folderList.setColour (juce::ListBox::backgroundColourId, fltheme::browserBg);
    folderList.setOutlineThickness (0);
    addAndMakeVisible (folderList);

    contentModel = std::make_unique<ContentListModel> (*this);
    contentList.setModel (contentModel.get());
    contentList.setRowHeight (contentRowH);
    contentList.setColour (juce::ListBox::backgroundColourId, fltheme::browserBg);
    contentList.setOutlineThickness (0);
    addAndMakeVisible (contentList);

    crumb.setJustificationType (juce::Justification::centredLeft);
    crumb.setFont (juce::FontOptions (11.5f));
    crumb.setColour (juce::Label::textColourId, fltheme::dimText);
    crumb.setBorderSize ({});
    crumb.setText ("-", juce::dontSendNotification);
    addAndMakeVisible (crumb);

    folderList.addKeyListener (this);
    contentList.addKeyListener (this);

    currentRoots = loadRoots();
    rebuildFolderList();

    for (size_t i = 0; i < currentRoots.size(); ++i)
        if (currentRoots[i].dir.isDirectory())
        {
            showRoot ((int) i);
            break;
        }

    if (selectedRoot < 0 && onStatus && ! currentRoots.empty())
        onStatus ("select a folder above to browse its samples");
}

BrowserPanel::~BrowserPanel()
{
    folderList.removeKeyListener (this);
    contentList.removeKeyListener (this);
    folderList.setModel (nullptr);
    contentList.setModel (nullptr);
}

void BrowserPanel::rebuildFolderList()
{
    folderList.updateContent();
    folderList.repaint();
}

void BrowserPanel::showRoot (int index)
{
    if (index < 0 || index >= (int) currentRoots.size())
        return;

    selectedRoot = index;
    currentDir = currentRoots[(size_t) index].dir;
    refreshEntries();
    folderList.repaint();

    if (! currentDir.isDirectory() && onStatus)
        onStatus ("folder is missing: " + currentRoots[(size_t) index].name);
}

void BrowserPanel::descend (const juce::File& dir)
{
    currentDir = dir;
    refreshEntries();
}

void BrowserPanel::goUp()
{
    if (selectedRoot < 0)
        return;

    auto rootDir = currentRoots[(size_t) selectedRoot].dir;
    auto candidate = currentDir.getParentDirectory();

    if (candidate == rootDir || candidate.isAChildOf (rootDir))
    {
        currentDir = candidate;
        refreshEntries();
    }
}

void BrowserPanel::refreshEntries()
{
    entries.clear();
    selectedFile = juce::File();

    if (selectedRoot < 0)
    {
        contentList.updateContent();
        contentList.deselectAllRows();
        crumb.setText ("-", juce::dontSendNotification);
        return;
    }

    const auto rootDir = currentRoots[(size_t) selectedRoot].dir;
    currentDir = rootDir;

    std::function<void (const juce::File&, int)> walk = [&] (const juce::File& dir, int depth)
    {
        std::vector<Entry> dirs, files;

        for (juce::DirectoryIterator it (dir, false); it.next();)
        {
            auto f = it.getFile();

            if (f.isHidden())
                continue;

            if (f.isDirectory())
                dirs.push_back ({ f, true, false, -1, depth, false });
            else if (BrowserFileFilter::extensionOf (f))
                files.push_back ({ f, false, false, -1, depth, false });
        }

        auto byName = [] (const Entry& a, const Entry& b)
        {
            return a.file.getFileName().compareIgnoreCase (b.file.getFileName()) < 0;
        };

        std::sort (dirs.begin(), dirs.end(), byName);
        std::sort (files.begin(), files.end(), byName);

        for (auto& d : dirs)
        {
            int n = 0;

            for (juce::DirectoryIterator cit (d.file, false); cit.next();)
            {
                auto c = cit.getFile();

                if (! c.isHidden() && (c.isDirectory() || BrowserFileFilter::extensionOf (c)))
                    ++n;
            }

            d.itemCount = n;

            auto expIt = expandedPaths.find (d.file.getFullPathName());
            d.expanded = expIt != expandedPaths.end() && expIt->second;
        }

        entries.insert (entries.end(), dirs.begin(), dirs.end());
        entries.insert (entries.end(), files.begin(), files.end());

        for (const auto& d : dirs)
            if (d.expanded)
                walk (d.file, depth + 1);
    };

    if (rootDir.isDirectory())
        walk (rootDir, 0);

    contentList.updateContent();
    contentList.deselectAllRows();

    crumb.setText (currentRoots[(size_t) selectedRoot].name, juce::dontSendNotification);
}

void BrowserPanel::toggleExpandDir (int row)
{
    if (row < 0 || row >= (int) entries.size())
        return;

    const auto& e = entries[(size_t) row];

    if (! e.isDir)
        return;

    auto key = e.file.getFullPathName();
    auto it = expandedPaths.find (key);

    if (it == expandedPaths.end())
        expandedPaths[key] = true;
    else
        it->second = ! it->second;

    refreshEntries();
}

void BrowserPanel::selectionChangedInContent (int row)
{
    if (row < 0 || row >= (int) entries.size())
        return;

    const auto& e = entries[(size_t) row];

    if (e.isDir || e.isUp)
        return;

    selectedFile = e.file;
    previewRequested (e.file);
    contentList.repaint();
}

juce::File BrowserPanel::getSelectedFile() const
{
    return selectedFile;
}

void BrowserPanel::previewRequested (const juce::File& f)
{
    if (! f.existsAsFile() || f.isDirectory())
        return;

    if (! BrowserFileFilter::extensionOf (f))
        return;

    if (f.hasFileExtension (".mid;.midi"))
    {
        if (onStatus)
            onStatus ("MIDI file - drag it onto a channel or the rack");

        return;
    }

    if (f == engine.currentPreviewFile())
        engine.retriggerPreview();
    else
        engine.playPreview (f);

    if (onStatus)
        onStatus ("Preview: " + f.getFileName());
}

bool BrowserPanel::handleEscape()
{
    engine.stopPreview();

    if (onStatus)
        onStatus ("Ready");

    return true;
}

bool BrowserPanel::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    return key == juce::KeyPress::escapeKey && handleEscape();
}

juce::File BrowserPanel::packsDirectory()
{
    return juce::File (FLCLONE_PACKS_PATH);
}

juce::File BrowserPanel::configFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("FlStudioClone")
               .getChildFile ("browser.json");
}

std::vector<BrowserPanel::Root> BrowserPanel::defaultRoots()
{
    return { { "Packs", packsDirectory() },
             { "User music", juce::File::getSpecialLocation (juce::File::userMusicDirectory) } };
}

std::vector<BrowserPanel::Root> BrowserPanel::loadRoots()
{
    auto f = configFile();

    if (! f.existsAsFile())
        return defaultRoots();

    auto parsed = juce::JSON::parse (f);
    std::vector<Root> roots;

    if (auto* arr = parsed.getArray())
    {
        for (auto& v : *arr)
        {
            if (auto* obj = v.getDynamicObject())
            {
                Root r;
                r.name = obj->getProperty ("name").toString();
                r.dir = juce::File (obj->getProperty ("path").toString());

                if (r.name.isNotEmpty())
                    roots.push_back (r);
            }
        }
    }

    return roots;
}

void BrowserPanel::saveRoots (const std::vector<Root>& roots)
{
    juce::Array<juce::var> arr;

    for (const auto& r : roots)
    {
        auto* obj = new juce::DynamicObject();
        obj->setProperty ("name", r.name);
        obj->setProperty ("path", r.dir.getFullPathName());
        arr.add (juce::var (obj));
    }

    configFile().getParentDirectory().createDirectory();
    configFile().replaceWithText (juce::JSON::toString (juce::var (arr), true));
}

void BrowserPanel::revealInFileManager (const juce::File& f)
{
    if (f.isDirectory())
    {
        f.startAsProcess();
        return;
    }

    const auto uri = juce::URL (f).toString (true);

    juce::StringArray gdbus;
    gdbus.add ("gdbus");
    gdbus.add ("call");
    gdbus.add ("--session");
    gdbus.add ("--dest");
    gdbus.add ("org.freedesktop.FileManager1");
    gdbus.add ("--object-path");
    gdbus.add ("/org/freedesktop/FileManager1");
    gdbus.add ("--method");
    gdbus.add ("org.freedesktop.FileManager1.ShowItems");
    gdbus.add ("['" + uri + "']");
    gdbus.add ("");

    juce::StringArray dbusSend;
    dbusSend.add ("dbus-send");
    dbusSend.add ("--session");
    dbusSend.add ("--print-reply");
    dbusSend.add ("--dest=org.freedesktop.FileManager1");
    dbusSend.add ("/org/freedesktop/FileManager1");
    dbusSend.add ("org.freedesktop.FileManager1.ShowItems");
    dbusSend.add ("array:string:" + uri);
    dbusSend.add ("string:");

    if (runTool (gdbus) || runTool (dbusSend))
        return;

    f.revealToUser();
}

bool BrowserPanel::addRootFolder (const juce::File& dir)
{
    if (! dir.isDirectory())
        return false;

    for (const auto& r : currentRoots)
    {
        if (r.dir == dir)
        {
            if (onStatus)
                onStatus ("Already in browser: " + dir.getFileName());

            return false;
        }
    }

    currentRoots.push_back ({ dir.getFileName(), dir });
    saveRoots (currentRoots);
    rebuildFolderList();
    showRoot ((int) currentRoots.size() - 1);

    if (onStatus)
        onStatus ("Added browser folder: " + dir.getFileName());

    return true;
}

void BrowserPanel::chooseAndAddFolder()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a browser folder",
                currentRoots.empty() ? juce::File::getSpecialLocation (juce::File::userHomeDirectory)
                                     : currentRoots.back().dir);
    chooser->launchAsync (juce::FileBrowserComponent::openMode
                            | juce::FileBrowserComponent::canSelectDirectories,
                          [this] (const juce::FileChooser& fc)
                          { addRootFolder (fc.getResult()); });
}

void BrowserPanel::showPlusMenu()
{
    enum { addFolder = 1, restoreDefaults };

    juce::PopupMenu m;
    m.addItem (addFolder, "Add folder...");

    if (currentRoots.empty())
    {
        m.addSeparator();
        m.addItem (restoreDefaults, "Restore default folders");
    }

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (folderHeader.get()),
                     [this] (int result)
                     {
                         if (result == addFolder)
                             chooseAndAddFolder();
                         else if (result == restoreDefaults)
                         {
                             currentRoots = defaultRoots();
                             saveRoots (currentRoots);
                             rebuildFolderList();

                             if (selectedRoot < 0 && ! currentRoots.empty())
                                 showRoot (0);

                             if (onStatus)
                                 onStatus ("Default folders restored");
                         }
                     });
}

void BrowserPanel::showBackgroundMenu()
{
    showPlusMenu();
}

void BrowserPanel::showFolderMenu (int rootIndex)
{
    if (rootIndex < 0 || rootIndex >= (int) currentRoots.size())
        return;

    enum { renameItem = 1, removeItem };

    juce::PopupMenu m;
    m.addItem (renameItem, "Rename...");
    m.addItem (removeItem, "Remove");

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&folderList),
                     [this, rootIndex] (int result)
                     {
                         if (rootIndex < 0 || rootIndex >= (int) currentRoots.size())
                             return;

                         if (result == renameItem)
                             renameRoot (rootIndex);
                         else if (result == removeItem)
                             removeRoot (rootIndex);
                     });
}

void BrowserPanel::renameRoot (int rootIndex)
{
    if (rootIndex < 0 || rootIndex >= (int) currentRoots.size())
        return;

    auto oldName = currentRoots[(size_t) rootIndex].name;
    auto* aw = new juce::AlertWindow ("Rename folder", "Display name:", juce::AlertWindow::NoIcon);
    aw->addTextEditor ("name", oldName);
    aw->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    aw->enterModalState (true,
        juce::ModalCallbackFunction::create (
            [sp = juce::Component::SafePointer<juce::AlertWindow> (aw),
             panelSafe = juce::Component::SafePointer<BrowserPanel> (this),
             rootIndex] (int res)
            {
                if (res == 1 && sp != nullptr && panelSafe != nullptr
                    && rootIndex < (int) panelSafe->currentRoots.size())
                {
                    auto newName = sp->getTextEditorContents ("name").trim();

                    if (newName.isNotEmpty())
                    {
                        panelSafe->currentRoots[(size_t) rootIndex].name = newName;
                        panelSafe->saveRoots (panelSafe->currentRoots);
                        panelSafe->rebuildFolderList();
                    }
                }
            }),
        true);
}

void BrowserPanel::removeRoot (int rootIndex)
{
    if (rootIndex < 0 || rootIndex >= (int) currentRoots.size())
        return;

    auto removedName = currentRoots[(size_t) rootIndex].name;
    currentRoots.erase (currentRoots.begin() + rootIndex);
    saveRoots (currentRoots);

    if (selectedRoot == rootIndex)
        selectedRoot = -1;
    else if (selectedRoot > rootIndex)
        --selectedRoot;

    if (selectedRoot < 0 && ! currentRoots.empty())
        showRoot (juce::jmin ((int) currentRoots.size() - 1, rootIndex));
    else if (selectedRoot >= 0)
        showRoot (selectedRoot);
    else
        refreshEntries();

    rebuildFolderList();

    if (onStatus)
        onStatus ("Removed browser folder: " + removedName);
}

void BrowserPanel::showItemMenu (const juce::File& f)
{
    enum { previewItem = 1, showInFileManager, openInFileManager, setAsRoot };

    juce::PopupMenu m;

    if (f.isDirectory())
    {
        m.addItem (openInFileManager, "Open in file manager");
        m.addSeparator();
        m.addItem (setAsRoot, "Set as browser root");
    }
    else
    {
        m.addItem (previewItem, "Preview");
        m.addItem (showInFileManager, "Show in file manager");
    }

    m.showMenuAsync (juce::PopupMenu::Options(),
                     [this, f] (int result)
                     {
                         if (result == previewItem)
                             previewRequested (f);
                         else if (result == showInFileManager || result == openInFileManager)
                             revealInFileManager (f);
                         else if (result == setAsRoot)
                             addRootFolder (f);
                     });
}

void BrowserPanel::paint (juce::Graphics& g)
{
    g.fillAll (fltheme::browserBg.darker (0.1f));

    if (dragOver)
    {
        g.setColour (fltheme::accent);
        g.drawRect (getLocalBounds().reduced (1), 2);
    }
}

void BrowserPanel::resized()
{
    auto b = getLocalBounds().reduced (4, 4);

    folderHeader->setBounds (b.removeFromTop (folderHeaderH));
    b.removeFromTop (2);

    const int rows = (int) currentRoots.size();
    const int foldersH = juce::jlimit (folderRowH, juce::jmax (folderRowH, getHeight() / 3),
                                       rows > 0 ? rows * folderRowH : folderRowH);
    folderList.setBounds (b.removeFromTop (foldersH));
    b.removeFromTop (4);

    crumb.setBounds (b.removeFromTop (crumbH));
    contentList.setBounds (b);
}

void BrowserPanel::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        showBackgroundMenu();
}

bool BrowserPanel::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (juce::File (f).isDirectory())
            return true;

    return false;
}

void BrowserPanel::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    repaint();

    for (const auto& p : files)
    {
        juce::File d (p);

        if (d.isDirectory())
            addRootFolder (d);
    }
}
