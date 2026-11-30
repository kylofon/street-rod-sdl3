// launcher.h -- the launcher window: choose the game folder and the program, then Play. The Game settings
// menu shows a page in the window for each group of settings: the cars (the original ones or the Street Rod
// SE data disk's) and the game's own switches, the graphics (the window) and the keys.
#pragma once

#include <wx/frame.h>

#include <vector>

#include "game.h"
#include "keys.h"

class wxButton;
class wxCheckBox;
class wxChoice;
class wxSimplebook;
class wxSizer;
class wxStaticBitmap;
class wxStaticText;
class wxTextCtrl;

extern const char* const APP_TITLE;

class LauncherFrame : public wxFrame {
public:
    LauncherFrame();

private:
    wxWindow* CreateMainPage(wxWindow* parent);
    wxWindow* CreateStartPage(wxWindow* parent);
    wxWindow* CreateGraphicsPage(wxWindow* parent);
    wxWindow* CreateKeysPage(wxWindow* parent);
    void CreateMenus();
#ifdef __WXMSW__
    WXLRESULT MSWWindowProc(WXUINT msg, WXWPARAM wParam, WXLPARAM lParam) override;
#endif

    // Checks the folder and the program again and enables Play and the controls to match.
    void UpdateState();
    void BrowseFolder();
    void BrowseProgram();
    void Play();
    void About();
    void Preferences();
    void SetTopmost(bool on);
    void Save();
    // The folder the game runs in: the chosen folder, or its datadisk folder for the SE cars.
    wxString PlayFolder() const;

    // The window fits the page shown: FitWidth is its width, the main page's or the wide one.
    int FitWidth(wxWindow* page, bool wide) const;
    void FitPage();
    // A Game settings page in place of the main one, and back; Apply saves the page, Cancel drops its edits.
    wxSizer* PageButtons(wxWindow* page, const wxString& what, wxButton* defaults = nullptr);
    void OpenPage(int page);
    void ClosePage();
    void ApplyPage();
    void CancelPage();
    // A page's controls from / to the saved settings.
    void ShowSaved(int page);
    void SavePage(int page);
    // Key bindings: a new key for action i, the buttons from edited_.
    void ChangeKey(int action);
    void ShowEditedKeys();

    wxSimplebook* book_ = nullptr;
    wxTextCtrl* folder_ = nullptr;
    wxTextCtrl* program_ = nullptr;
    wxStaticBitmap* statusIcon_ = nullptr;
    wxStaticText* statusNote_ = nullptr;
    int noteWidth_ = 0;  // the status note wraps at this width
    wxChoice* cars_ = nullptr;     // the original cars / the data disk's
    wxStaticText* carsNote_ = nullptr;
    wxCheckBox* demo_ = nullptr;
    wxCheckBox* autoDrive_ = nullptr;
    wxCheckBox* noMouse_ = nullptr;
    wxChoice* scale_ = nullptr;
    wxCheckBox* fullscreen_ = nullptr;
    wxButton* play_ = nullptr;
    // The Key bindings page: one button per action.
    std::vector<wxButton*> keyButtons_;
    keys::Bindings bindings_;  // saved
    keys::Bindings edited_;    // on the Key bindings page

    GameFolder game_;
    bool topmost_ = false;
    bool loading_ = true;  // no edits are recorded while the window is built
};
