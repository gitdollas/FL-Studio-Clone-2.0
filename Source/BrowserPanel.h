#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "AudioEngine.h"

struct BrowserFileFilter : juce::FileFilter
{
    BrowserFileFilter() : FileFilter ("audio") {}

    static bool isSupportedExtension (const juce::String& ext)
    {
        static const juce::StringArray exts { "wav", "aif", "aiff", "mp3", "ogg",
                                              "flac", "mid", "midi" };
        return exts.contains (ext.toLowerCase());
    }

    static bool extensionOf (const juce::File& f)
    {
        return isSupportedExtension (f.getFileExtension().fromFirstOccurrenceOf (".", false, false));
    }

    bool isFileSuitable (const juce::File& f) const override { return extensionOf (f); }
    bool isDirectorySuitable (const juce::File&) const override { return true; }
};

class BrowserPanel : public juce::Component,
                     private juce::KeyListener,
                     public juce::FileDragAndDropTarget
{
public:
    struct Root
    {
        juce::String name;
        juce::File dir;
    };

    BrowserPanel (AudioEngine& engine, std::function<void (const juce::String&)> onStatus);
    ~BrowserPanel() override;

    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

    juce::File getSelectedFile() const;

private:
    struct Entry
    {
        juce::File file;
        bool isDir = false;
        bool isUp = false;
        int itemCount = -1;
        int depth = 0;
        bool expanded = false;
    };

    class FolderRow;
    class FolderListModel;
    class ContentListModel;
    class FolderHeader;
    friend class FolderRow;
    friend class ContentRow;

    void previewRequested (const juce::File&);
    bool handleEscape();

    void rebuildFolderList();
    void showRoot (int index);
    void descend (const juce::File& dir);
    void goUp();
    void refreshEntries();
    void toggleExpandDir (int row);
    void selectionChangedInContent (int row);

    bool addRootFolder (const juce::File& dir);
    void chooseAndAddFolder();
    void showPlusMenu();
    void showBackgroundMenu();
    void showFolderMenu (int rootIndex);
    void renameRoot (int rootIndex);
    void removeRoot (int rootIndex);
    void showItemMenu (const juce::File& f);

    static juce::File packsDirectory();
    static juce::File configFile();
    static std::vector<Root> defaultRoots();
    static std::vector<Root> loadRoots();
    static void saveRoots (const std::vector<Root>&);
    static void revealInFileManager (const juce::File&);

    bool keyPressed (const juce::KeyPress&, juce::Component*) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }

    AudioEngine& engine;
    std::function<void (const juce::String&)> onStatus;
    BrowserFileFilter filter;

    class FolderHeader;
    std::unique_ptr<FolderHeader> folderHeader;

    juce::ListBox folderList { "folders" };
    juce::ListBox contentList { "content" };
    std::unique_ptr<FolderListModel> folderModel;
    std::unique_ptr<ContentListModel> contentModel;

    juce::Label crumb;
    std::vector<Entry> entries;
    std::map<juce::String, bool> expandedPaths;
    juce::File selectedFile;
    juce::File currentDir;
    int selectedRoot = -1;

    std::vector<Root> currentRoots;
    std::unique_ptr<juce::FileChooser> chooser;
    bool dragOver = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BrowserPanel)
};
