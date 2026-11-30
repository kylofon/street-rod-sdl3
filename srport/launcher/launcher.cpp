// launcher.cpp -- the launcher window, its menus and the Game settings pages.
#include "launcher.h"

#include <wx/artprov.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/dialog.h>
#include <wx/dirdlg.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/hyperlink.h>
#include <wx/menu.h>
#include <wx/msgdlg.h>
#include <wx/panel.h>
#include <wx/simplebook.h>
#include <wx/sizer.h>
#include <wx/statbmp.h>
#include <wx/statbox.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>

#ifdef __WXMSW__
#include <wx/msw/wrapcctl.h>
#include <shellapi.h>
#endif

#include "icon.h"
#include "settings.h"
#include "version.h"

const char* const APP_TITLE = "Street Rod";

namespace {

const char* const WEBSITE = "https://kkania.com";
const char* const SUPPORT = "https://buymeacoffee.com/krzysztofkania";
const char* const SECTION = "Game";

// The book's pages: the main one, then the Game settings pages in the menu's order.
const int PAGE_MAIN = 0, PAGE_START = 1, PAGE_GRAPHICS = 2, PAGE_KEYS = 3, PAGE_COUNT = 4;
// The Game settings items, ID_PAGES + PAGE_*.
const int ID_ABOUT = wxID_HIGHEST + 1, ID_PAGES = wxID_HIGHEST + 10;
const char* const PAGE_ITEMS[PAGE_COUNT] = {
    nullptr, "&Start…", "&Graphics…", "&Key bindings…",
};

// The window's client width: every page has the main page's, a page that can't fit in it the wide one.
const int PAGE_WIDTH = 520, WIDE_WIDTH = 780;

const int MIN_SCALE = 1, MAX_SCALE = 6, DEFAULT_SCALE = 3;

#ifdef __WXMSW__
HRESULT CALLBACK AboutCallback(HWND hwnd, UINT msg, WPARAM, LPARAM lp, LONG_PTR) {
    if (msg == TDN_HYPERLINK_CLICKED)
        ShellExecuteW(hwnd, L"open", reinterpret_cast<LPCWSTR>(lp), nullptr, nullptr, SW_SHOWNORMAL);
    return S_OK;
}
#else
// A label and a link on one line, for the portable About box.
void AddLink(wxWindow* parent, wxSizer* sizer, const wxString& label, const wxString& text, const wxString& url) {
    auto* line = new wxBoxSizer(wxHORIZONTAL);
    line->Add(new wxStaticText(parent, wxID_ANY, label + " "), 0, wxALIGN_CENTER_VERTICAL);
    line->Add(new wxHyperlinkCtrl(parent, wxID_ANY, text, url), 0, wxALIGN_CENTER_VERTICAL);
    sizer->Add(line);
}
#endif

// The blue (i) with an explanation in its tooltip, instead of a line of text.
wxStaticBitmap* InfoIcon(wxWindow* parent, const wxString& text) {
    auto* icon = new wxStaticBitmap(parent, wxID_ANY, wxArtProvider::GetBitmapBundle(wxART_INFORMATION, wxART_MENU));
    icon->SetToolTip(text);
    return icon;
}

// An (i) at the end of a row of controls.
void AddInfo(wxSizer* row, wxWindow* parent, const wxString& text) {
    row->Add(InfoIcon(parent, text), 0, wxALIGN_CENTER_VERTICAL | wxLEFT, parent->FromDIP(6));
}

// A label, a text field and a Browse button in a row of a two-column grid.
wxTextCtrl* PathRow(wxWindow* parent, wxFlexGridSizer* grid, const wxString& label, const wxString& tip,
                    wxButton** browse) {
    grid->Add(new wxStaticText(parent, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
    auto* row = new wxBoxSizer(wxHORIZONTAL);
    auto* text = new wxTextCtrl(parent, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(parent->FromDIP(300), -1));
    text->SetToolTip(tip);
    *browse = new wxButton(parent, wxID_ANY, "B&rowse...");
    row->Add(text, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, parent->FromDIP(8));
    row->Add(*browse, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(row, 1, wxEXPAND);
    return text;
}

// A Game settings page: a bold heading only on a page of several sections (with its intro in an (i) after it),
// the page's controls and its buttons. A page of one section has no heading and no `info`; its controls start
// at the top.
void LayOutPage(wxWindow* page, const wxString& title, const wxString& info, wxSizer* content, wxSizer* buttons) {
    const int margin = page->FromDIP(12);
    auto* all = new wxBoxSizer(wxVERTICAL);
    if (!title.empty()) {
        auto* heading = new wxStaticText(page, wxID_ANY, title);
        heading->SetFont(page->GetFont().Bold().Scaled(1.2f));
        auto* headingRow = new wxBoxSizer(wxHORIZONTAL);
        headingRow->Add(heading, 0, wxALIGN_CENTER_VERTICAL);
        if (!info.empty()) AddInfo(headingRow, page, info);
        all->Add(headingRow, 0, wxLEFT | wxRIGHT | wxTOP, margin);
    }
    all->Add(content, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(buttons, 0, wxEXPAND | wxALL, margin);
    page->SetSizer(all);
}

wxString SavesText(int n) {
    return n == 0 ? wxString("no saved games") : n == 1 ? wxString("1 saved game") : wxString::Format("%d saved games", n);
}

}  // namespace

LauncherFrame::LauncherFrame()
    : wxFrame(nullptr, wxID_ANY, APP_TITLE, wxDefaultPosition, wxDefaultSize,
              wxDEFAULT_FRAME_STYLE & ~(wxRESIZE_BORDER | wxMAXIMIZE_BOX)) {
    SetIcons(AppIcons());
    topmost_ = settings::GetInt("Preferences", "AlwaysOnTop", 0) != 0;
    if (topmost_) SetWindowStyleFlag(GetWindowStyleFlag() | wxSTAY_ON_TOP);

    bindings_ = keys::Load();
    edited_ = bindings_;

    // The launcher and, in its place while one is open, a Game settings page (PAGE_*).
    book_ = new wxSimplebook(this);
    book_->AddPage(CreateMainPage(book_), "Game");
    book_->AddPage(CreateStartPage(book_), "Start");
    book_->AddPage(CreateGraphicsPage(book_), "Graphics");
    book_->AddPage(CreateKeysPage(book_), "Key bindings");
    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(book_, 1, wxEXPAND);
    SetSizer(all);
    CreateMenus();

    // Settings from the last run.
    wxString dir = settings::GetString(SECTION, "GameFolder", "");
    wxString program = settings::GetString(SECTION, "Program", "");
    folder_->ChangeValue(dir.empty() ? DefaultGameDir() : dir);
    program_->ChangeValue(program.empty() ? DefaultProgram() : program);
    for (int page = PAGE_MAIN + 1; page < PAGE_COUNT; ++page) ShowSaved(page);
    loading_ = false;
    UpdateState();

    Bind(wxEVT_ACTIVATE, [this](wxActivateEvent& event) {
        if (event.GetActive()) UpdateState();  // files may have been copied in, games saved meanwhile
        event.Skip();
    });
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) {
        Save();
        Destroy();
    });
    // Esc leaves a settings page, as its Cancel does.
    Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& event) {
        if (event.GetKeyCode() == WXK_ESCAPE && book_->GetSelection() != PAGE_MAIN)
            CancelPage();
        else
            event.Skip();
    });

    FitPage();
    if (!settings::RestoreWindowPosition(SECTION, this)) Centre();
}

wxWindow* LauncherFrame::CreateMainPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int margin = FromDIP(12), gap = FromDIP(8), small = FromDIP(4);

    // Game files
    auto* filesBox = new wxStaticBoxSizer(wxVERTICAL, page, "Game files");
    wxWindow* fb = filesBox->GetStaticBox();
    auto* filesGrid = new wxFlexGridSizer(2, gap, gap);
    filesGrid->AddGrowableCol(1);
    wxButton* browseFolder = nullptr;
    wxButton* browseProgram = nullptr;
    folder_ = PathRow(fb, filesGrid, "&Folder:",
                      "The folder with the original game's files (SR.EXE, LIB1, LIB2, HOT_DATA ...).", &browseFolder);
    program_ = PathRow(fb, filesGrid, "&Program:", "srport, the game.", &browseProgram);
    auto* statusRow = new wxBoxSizer(wxHORIZONTAL);
    statusIcon_ = new wxStaticBitmap(fb, wxID_ANY, wxArtProvider::GetBitmapBundle(wxART_WARNING, wxART_MENU));
    statusNote_ = new wxStaticText(fb, wxID_ANY, wxEmptyString);
    statusRow->Add(statusIcon_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, small);
    statusRow->Add(statusNote_, 1, wxALIGN_CENTER_VERTICAL);
    // The note wraps to the box's width instead of widening the window.
    int boxTop = 0, boxSide = 0;
    filesBox->GetStaticBox()->GetBordersForSizer(&boxTop, &boxSide);
    noteWidth_ = FromDIP(PAGE_WIDTH) - 2 * (margin + boxSide + gap) - statusIcon_->GetBestSize().x - small;
    filesBox->Add(filesGrid, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, gap);
    filesBox->Add(statusRow, 0, wxEXPAND | wxALL, gap);
    folder_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
        if (!loading_) UpdateState();
    });
    program_->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
        if (!loading_) UpdateState();
    });
    browseFolder->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { BrowseFolder(); });
    browseProgram->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { BrowseProgram(); });

    // Buttons
    auto* buttons = new wxBoxSizer(wxHORIZONTAL);
    play_ = new wxButton(page, wxID_ANY, "&Play");
    auto* close = new wxButton(page, wxID_CLOSE, "Close");
    buttons->AddStretchSpacer();
    buttons->Add(play_, 0, wxRIGHT, gap);
    buttons->Add(close);
    play_->SetDefault();
    play_->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Play(); });
    close->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });

    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(filesBox, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, margin);
    all->Add(buttons, 0, wxEXPAND | wxALL, margin);
    page->SetSizer(all);
    return page;
}

// Apply and Cancel for a Game settings page, after a Default button if there is one; `what` names the
// page's values in the tooltips.
wxSizer* LauncherFrame::PageButtons(wxWindow* page, const wxString& what, wxButton* defaults) {
    const int gap = FromDIP(8);
    auto* buttons = new wxBoxSizer(wxHORIZONTAL);
    auto* apply = new wxButton(page, wxID_APPLY, "&Apply");
    apply->SetToolTip(wxString::Format("Keep these %s and go back.", what));
    auto* cancel = new wxButton(page, wxID_CANCEL, "Cancel");
    cancel->SetToolTip(wxString::Format("Go back without changing the %s.", what));
    if (defaults) buttons->Add(defaults);
    buttons->AddStretchSpacer();
    buttons->Add(apply, 0, wxRIGHT, gap);
    buttons->Add(cancel);
    apply->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { ApplyPage(); });
    cancel->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { CancelPage(); });
    return buttons;
}

wxWindow* LauncherFrame::CreateStartPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int gap = FromDIP(8), small = FromDIP(4);

    auto* content = new wxBoxSizer(wxVERTICAL);
    auto* carsRow = new wxBoxSizer(wxHORIZONTAL);
    carsRow->Add(new wxStaticText(page, wxID_ANY, "&Cars:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, gap);
    cars_ = new wxChoice(page, wxID_ANY, wxDefaultPosition, wxSize(FromDIP(300), -1));
    cars_->Append("The original cars");
    cars_->Append("Street Rod SE: the data disk's 25 cars (default)");
    cars_->SetToolTip("Street Rod SE (in the game folder's datadisk folder) replaces the cars with those of the "
                      "Street Rod car data disks. It keeps its own saved games.");
    carsRow->Add(cars_, 0, wxALIGN_CENTER_VERTICAL);
    AddInfo(carsRow, page,
            "The cars the game plays with, and the original game's own switches (demo, auto, nomouse).");
    content->Add(carsRow);
    carsNote_ = new wxStaticText(page, wxID_ANY, wxEmptyString);
    content->Add(carsNote_, 0, wxTOP, gap);
    demo_ = new wxCheckBox(page, wxID_ANY, "&Demo: the game plays itself (Esc ends it)");
    demo_->SetToolTip("The original's \"demo\" switch: a self-running game with $10,000 and an opponent called "
                      "The Geek.");
    autoDrive_ = new wxCheckBox(page, wxID_ANY, "Races &drive themselves");
    autoDrive_->SetToolTip("The original's \"auto\" switch: the computer steers, accelerates and shifts in races.");
    noMouse_ = new wxCheckBox(page, wxID_ANY, "&No mouse (keyboard and joystick only)");
    noMouse_->SetToolTip("The original's \"nomouse\" switch.");
    content->Add(demo_, 0, wxTOP, gap);
    content->Add(autoDrive_, 0, wxTOP, small);
    content->Add(noMouse_, 0, wxTOP, small);
    cars_->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { UpdateState(); });

    LayOutPage(page, wxEmptyString, wxEmptyString, content, PageButtons(page, "choices"));
    return page;
}

wxWindow* LauncherFrame::CreateGraphicsPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int gap = FromDIP(8);

    auto* content = new wxBoxSizer(wxVERTICAL);
    auto* grid = new wxFlexGridSizer(2, gap, gap);
    grid->Add(new wxStaticText(page, wxID_ANY, "&Window size:"), 0, wxALIGN_CENTER_VERTICAL);
    scale_ = new wxChoice(page, wxID_ANY);
    for (int s = MIN_SCALE; s <= MAX_SCALE; ++s) scale_->Append(wxString::Format(L"%d × %d", 320 * s, 240 * s));
    scale_->SetToolTip("The window's size when the game starts. Alt+Enter switches to full screen.");
    grid->Add(scale_, 0, wxALIGN_CENTER_VERTICAL);
    content->Add(grid);
    fullscreen_ = new wxCheckBox(page, wxID_ANY, "Start in f&ull screen (Alt+Enter switches)");
    content->Add(fullscreen_, 0, wxTOP, gap);

    LayOutPage(page, wxEmptyString, wxEmptyString, content, PageButtons(page, "graphics settings"));
    return page;
}

wxWindow* LauncherFrame::CreateKeysPage(wxWindow* parent) {
    auto* page = new wxPanel(parent);
    const int margin = FromDIP(12), gap = FromDIP(8), small = FromDIP(4);

    // A box per group with a label and a key button per action. Game shares its column with the keys that
    // can't be changed.
    wxStaticBoxSizer* boxes[keys::GROUP_COUNT];
    wxFlexGridSizer* grids[keys::GROUP_COUNT];
    for (int g = 0; g < keys::GROUP_COUNT; ++g) {
        boxes[g] = new wxStaticBoxSizer(wxVERTICAL, page, keys::GROUP_TITLES[g]);
        grids[g] = new wxFlexGridSizer(2, small, gap);
        grids[g]->AddGrowableCol(1);
        boxes[g]->Add(grids[g], 0, wxEXPAND | wxALL, gap);  // the key buttons take the column's width
    }
    for (int i = 0; i < keys::ACTION_COUNT; ++i) {
        const keys::Action& a = keys::ACTIONS[i];
        wxWindow* box = boxes[a.group]->GetStaticBox();
        grids[a.group]->Add(new wxStaticText(box, wxID_ANY, a.label), 0, wxALIGN_CENTER_VERTICAL);
        auto* button = new wxButton(box, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(FromDIP(120), -1));
        button->Bind(wxEVT_BUTTON, [this, i](wxCommandEvent&) { ChangeKey(i); });
        grids[a.group]->Add(button, 0, wxEXPAND);
        keyButtons_.push_back(button);
    }
    auto* fixedBox = new wxStaticBoxSizer(wxVERTICAL, page, "Keys that keep their job");
    wxWindow* xb = fixedBox->GetStaticBox();
    auto* fixedGrid = new wxFlexGridSizer(2, small, FromDIP(16));
    for (int i = 0; i < keys::FIXED_COUNT; ++i) {
        fixedGrid->Add(new wxStaticText(xb, wxID_ANY, keys::FIXED[i].keys));
        fixedGrid->Add(new wxStaticText(xb, wxID_ANY, keys::FIXED[i].what));
    }
    fixedBox->Add(fixedGrid, 0, wxALL, gap);

    auto* left = new wxBoxSizer(wxVERTICAL);
    left->Add(boxes[keys::DRIVING], 0, wxEXPAND);
    left->Add(boxes[keys::GEARS], 0, wxEXPAND | wxTOP, margin);
    auto* right = new wxBoxSizer(wxVERTICAL);
    right->Add(boxes[keys::GAME], 0, wxEXPAND);
    right->Add(fixedBox, 0, wxEXPAND | wxTOP, margin);
    auto* columns = new wxBoxSizer(wxHORIZONTAL);
    // The columns share the page's width.
    columns->Add(left, 1, wxEXPAND);
    columns->Add(right, 1, wxEXPAND | wxLEFT, margin);

    auto* defaults = new wxButton(page, wxID_ANY, "&Default");
    defaults->SetToolTip("Put every key back as the game has it.");
    defaults->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        edited_ = keys::Defaults();
        ShowEditedKeys();
    });

    LayOutPage(page, "Key bindings",
               "Click a key to change it. The keys apply in races; elsewhere the game keeps its own.\n"
               "Keys are the keyboard's places, whatever its layout.",
               columns, PageButtons(page, "keys", defaults));
    return page;
}

void LauncherFrame::ShowEditedKeys() {
    for (int i = 0; i < keys::ACTION_COUNT; ++i) {
        const wxString name = keys::Name(edited_[i]);
        // Buttons treat '&' as a mnemonic marker.
        wxString label = name;
        label.Replace("&", "&&");
        keyButtons_[i]->SetLabel(label);
        keyButtons_[i]->SetToolTip(wxString::Format("%s: %s. Click to change it.", keys::ACTIONS[i].label, name));
        // A key that differs from the game's own stands out.
        wxFont font = keyButtons_[i]->GetParent()->GetFont();
        if (edited_[i] != keys::ACTIONS[i].def) font.MakeBold();
        keyButtons_[i]->SetFont(font);
    }
    book_->GetPage(PAGE_KEYS)->Layout();
}

void LauncherFrame::ChangeKey(int action) {
    const wxString label = keys::ACTIONS[action].label;
    const int key = keys::AskKey(this, label);
    if (key < 0 || key == edited_[action]) return;
    if (key != 0) {
        for (int other = 0; other < keys::ACTION_COUNT; ++other) {
            if (other == action || edited_[other] != key) continue;
            const wxString question = wxString::Format(
                "%s is already the key for %s.\n\nUse it for %s instead? %s will have no key.", keys::Name(key),
                keys::ACTIONS[other].label, label, keys::ACTIONS[other].label);
            if (wxMessageBox(question, "Key bindings", wxYES_NO | wxICON_QUESTION, this) != wxYES) return;
            edited_[other] = 0;
        }
    }
    edited_[action] = key;
    ShowEditedKeys();
}

void LauncherFrame::CreateMenus() {
    auto* file = new wxMenu;
    file->Append(wxID_PREFERENCES, wxString::FromUTF8("&Preferences…"));
    file->AppendSeparator();
    file->Append(wxID_EXIT, "E&xit\tAlt+F4");
    auto* settingsMenu = new wxMenu;
    for (int page = PAGE_MAIN + 1; page < PAGE_COUNT; ++page)
        settingsMenu->Append(ID_PAGES + page, wxString::FromUTF8(PAGE_ITEMS[page]));

    auto* bar = new wxMenuBar;
    bar->Append(file, "&File");
    bar->Append(settingsMenu, "&Game settings");
#ifndef __WXMSW__
    auto* about = new wxMenu;
    about->Append(ID_ABOUT, wxString::FromUTF8("&About ") + APP_TITLE + wxString::FromUTF8("…"));
    bar->Append(about, "A&bout");
#endif
    SetMenuBar(bar);
#ifdef __WXMSW__
    // A top-level About item that acts straight away, which wxWidgets menus
    // can't express; MSWWindowProc handles its command.
    const HMENU native = static_cast<HMENU>(bar->GetHMenu());
    AppendMenuW(native, MF_STRING, ID_ABOUT, L"A&bout");
    DrawMenuBar(static_cast<HWND>(GetHWND()));
#endif

    Bind(wxEVT_MENU, [this](wxCommandEvent&) { Close(); }, wxID_EXIT);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { Preferences(); }, wxID_PREFERENCES);
    Bind(wxEVT_MENU, [this](wxCommandEvent& event) { OpenPage(event.GetId() - ID_PAGES); }, ID_PAGES + PAGE_MAIN + 1,
         ID_PAGES + PAGE_COUNT - 1);
    Bind(wxEVT_MENU, [this](wxCommandEvent&) { About(); }, ID_ABOUT);
}

#ifdef __WXMSW__
WXLRESULT LauncherFrame::MSWWindowProc(WXUINT msg, WXWPARAM wParam, WXLPARAM lParam) {
    if (msg == WM_COMMAND && LOWORD(wParam) == ID_ABOUT && lParam == 0) {
        CallAfter([this] { About(); });
        return 0;
    }
    return wxFrame::MSWWindowProc(msg, wParam, lParam);
}
#endif

wxString LauncherFrame::PlayFolder() const {
    if (cars_->GetSelection() == 1 && !game_.dataDisk.empty()) return game_.dataDisk;
    return folder_->GetValue();
}

void LauncherFrame::UpdateState() {
    const wxString dir = folder_->GetValue(), program = program_->GetValue();
    game_ = ReadGameFolder(dir);
    const bool haveProgram = wxFileName::FileExists(program);

    // The data disk choice: only when the folder has a complete datadisk folder.
    const bool diskChoice = game_.missing.empty() && !game_.dataDisk.empty();
    cars_->Enable(diskChoice);
    const bool useDisk = diskChoice && cars_->GetSelection() == 1;
    const GameFolder played = useDisk ? ReadGameFolder(game_.dataDisk) : game_;
    if (!game_.missing.empty())
        carsNote_->SetLabel(wxEmptyString);
    else if (useDisk)
        carsNote_->SetLabel(wxString::Format("Plays in %s: %s.", wxFileName(game_.dataDisk).GetFullName(),
                                             SavesText(played.saves)));
    else if (game_.se)
        carsNote_->SetLabel("This folder is Street Rod SE: its cars are the data disk's.");
    else if (game_.dataDisk.empty())
        carsNote_->SetLabel("No datadisk folder with Street Rod SE here: the original cars are used.");
    else
        carsNote_->SetLabel(wxEmptyString);

    wxString note;
    if (!game_.missing.empty())
        note = wxString::Format("This folder needs the game's files: %s is missing.", game_.missing);
    else if (!haveProgram)
        note = wxString::Format("%s isn't there.", wxFileName(program).GetFullName());
    else
        note = wxString::Format("Found %s, %s.", game_.se ? "Street Rod SE" : "Street Rod", SavesText(game_.saves));
    const bool ok = haveProgram && game_.missing.empty();
    statusIcon_->Show(!ok);
    statusNote_->SetLabel(note);
    statusNote_->Wrap(noteWidth_);
    play_->Enable(ok);
    // The notes change their pages' sizes.
    book_->GetPage(PAGE_MAIN)->Layout();
    book_->GetPage(PAGE_START)->Layout();
    FitPage();
}

void LauncherFrame::BrowseFolder() {
    wxDirDialog dialog(this, "Choose the folder with the game's files", folder_->GetValue(),
                       wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);
    if (dialog.ShowModal() == wxID_OK) folder_->SetValue(dialog.GetPath());  // raises wxEVT_TEXT
}

void LauncherFrame::BrowseProgram() {
    wxFileName current(program_->GetValue());
#ifdef __WXMSW__
    const char* const filter = "Programs (*.exe)|*.exe|All files (*.*)|*.*";
#else
    const char* const filter = "All files|*";
#endif
    wxFileDialog dialog(this, "Choose srport", current.GetPath(), current.GetFullName(), filter,
                        wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dialog.ShowModal() == wxID_OK) program_->SetValue(dialog.GetPath());  // raises wxEVT_TEXT
}

void LauncherFrame::Play() {
    Save();
    GameOptions options;
    options.program = wxFileName(program_->GetValue()).GetFullPath();
    options.gameDir = wxFileName(PlayFolder()).GetFullPath();
    options.demo = demo_->GetValue();
    options.autoDrive = autoDrive_->GetValue();
    options.noMouse = noMouse_->GetValue();
    options.scale = scale_->GetSelection() + MIN_SCALE;
    options.fullscreen = fullscreen_->GetValue();
    options.keys = keys::Argument(bindings_);
    wxString error;
    if (!LaunchGame(options, error)) wxMessageBox(error, APP_TITLE, wxOK | wxICON_ERROR, this);
}

void LauncherFrame::Save() {
    // A folder or program left at its default is stored empty, so it follows the launcher if it moves.
    const wxString dir = folder_->GetValue(), program = program_->GetValue();
    settings::SetString(SECTION, "GameFolder",
                        wxFileName(dir).SameAs(wxFileName(DefaultGameDir())) ? wxString() : dir);
    settings::SetString(SECTION, "Program",
                        wxFileName(program).SameAs(wxFileName(DefaultProgram())) ? wxString() : program);
    // The Game settings pages save theirs on Apply.
    settings::SaveWindowPosition(SECTION, this);
}

void LauncherFrame::Preferences() {
    wxDialog dialog(this, wxID_ANY, "Preferences");
    auto* all = new wxBoxSizer(wxVERTICAL);
    auto* topmost = new wxCheckBox(&dialog, wxID_ANY, "Always on &top");
    topmost->SetValue(topmost_);
    topmost->SetToolTip("Keep the launcher above other windows.");
    all->Add(topmost, 0, wxALL, dialog.FromDIP(12));
    all->Add(dialog.CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM,
             dialog.FromDIP(12));
    dialog.SetSizerAndFit(all);
    dialog.SetMinSize(wxSize(dialog.FromDIP(300), -1));
    dialog.Fit();
    dialog.CentreOnParent();
    topmost->SetFocus();
    if (dialog.ShowModal() != wxID_OK) return;
    if (topmost->GetValue() != topmost_) SetTopmost(topmost->GetValue());
}

void LauncherFrame::SetTopmost(bool on) {
    topmost_ = on;
    const long style = GetWindowStyleFlag();
    SetWindowStyleFlag(on ? style | wxSTAY_ON_TOP : style & ~wxSTAY_ON_TOP);
    settings::SetInt("Preferences", "AlwaysOnTop", on ? 1 : 0);
}

// A page's width: the main page's, or the wide one; a page that needs more gets what it needs.
int LauncherFrame::FitWidth(wxWindow* page, bool wide) const {
    return wxMax(FromDIP(wide ? WIDE_WIDTH : PAGE_WIDTH), page->GetBestSize().x);
}

// The window takes the height of the page shown (the book on its own would take the largest page's) and keeps
// its width, except on the wide page (Key bindings' two columns).
void LauncherFrame::FitPage() {
    wxWindow* page = book_->GetCurrentPage();
    SetClientSize(FitWidth(page, book_->GetSelection() == PAGE_KEYS), page->GetBestSize().y);
}

// A Game settings page starts from the saved settings; the menu's pages wait until it is closed.
void LauncherFrame::OpenPage(int page) {
    if (book_->GetSelection() == page) return;
    ShowSaved(page);
    book_->ChangeSelection(page);
    UpdateState();  // enables the page's controls and fits the window to it
    for (int p = PAGE_MAIN + 1; p < PAGE_COUNT; ++p) GetMenuBar()->Enable(ID_PAGES + p, false);
    SetDefaultItem(book_->GetPage(page)->FindWindow(wxID_APPLY));
    switch (page) {
    case PAGE_START: (cars_->IsEnabled() ? static_cast<wxWindow*>(cars_) : demo_)->SetFocus(); break;
    case PAGE_GRAPHICS: scale_->SetFocus(); break;
    case PAGE_KEYS: keyButtons_.front()->SetFocus(); break;
    }
}

void LauncherFrame::ClosePage() {
    book_->ChangeSelection(PAGE_MAIN);
    UpdateState();  // fits the window to the main page
    for (int p = PAGE_MAIN + 1; p < PAGE_COUNT; ++p) GetMenuBar()->Enable(ID_PAGES + p, true);
    SetDefaultItem(play_);
    play_->SetFocus();
}

void LauncherFrame::ApplyPage() {
    SavePage(book_->GetSelection());
    ClosePage();
}

void LauncherFrame::CancelPage() {
    ShowSaved(book_->GetSelection());
    ClosePage();
}

// A page's controls from the saved settings: when the window opens, when the page opens and on its Cancel.
void LauncherFrame::ShowSaved(int page) {
    switch (page) {
    case PAGE_START:
        // The data disk's cars are the default (key "Cars": 1 = data disk, 0 = original). Launchers before
        // 0.1.0 stored DataDisk=0 without asking; that old key is no longer read.
        cars_->SetSelection(settings::GetInt(SECTION, "Cars", 1) != 0 ? 1 : 0);
        demo_->SetValue(settings::GetInt(SECTION, "Demo", 0) != 0);
        autoDrive_->SetValue(settings::GetInt(SECTION, "Auto", 0) != 0);
        noMouse_->SetValue(settings::GetInt(SECTION, "NoMouse", 0) != 0);
        break;
    case PAGE_GRAPHICS:
        scale_->SetSelection(
            wxMax(MIN_SCALE, wxMin(MAX_SCALE, settings::GetInt(SECTION, "Scale", DEFAULT_SCALE))) - MIN_SCALE);
        fullscreen_->SetValue(settings::GetInt(SECTION, "Fullscreen", 0) != 0);
        break;
    case PAGE_KEYS:
        edited_ = bindings_;
        ShowEditedKeys();
        break;
    }
}

// A page's Apply: its controls become the saved settings.
void LauncherFrame::SavePage(int page) {
    switch (page) {
    case PAGE_START:
        settings::SetInt(SECTION, "Cars", cars_->GetSelection() == 1 ? 1 : 0);
        settings::SetInt(SECTION, "Demo", demo_->GetValue() ? 1 : 0);
        settings::SetInt(SECTION, "Auto", autoDrive_->GetValue() ? 1 : 0);
        settings::SetInt(SECTION, "NoMouse", noMouse_->GetValue() ? 1 : 0);
        break;
    case PAGE_GRAPHICS:
        settings::SetInt(SECTION, "Scale", scale_->GetSelection() + MIN_SCALE);
        settings::SetInt(SECTION, "Fullscreen", fullscreen_->GetValue() ? 1 : 0);
        break;
    case PAGE_KEYS:
        bindings_ = edited_;
        keys::Save(bindings_);
        break;
    }
}

void LauncherFrame::About() {
    const wxString title = wxString("About ") + APP_TITLE;
    const wxString heading = wxString(APP_TITLE) + " " + APP_VERSION_TEXT;
    const wxString blurb = "Starts srport, the SDL3 port of Street Rod (California Dreams, 1989).";
#ifdef __WXMSW__
    // The Windows task dialog.
    const wxString content = wxString::Format(
        "%s\n\n"
        "Author: Krzysztof Kania\n"
        "Website: <a href=\"%s\">kkania.com</a>\n"
        "Support: <a href=\"%s\">buymeacoffee.com/krzysztofkania</a>",
        blurb, WEBSITE, SUPPORT);
    wxIcon icon;
    icon.CopyFromBitmap(AppBitmap(FromDIP(32)));
    TASKDIALOGCONFIG dialog{};
    dialog.cbSize = sizeof dialog;
    dialog.hwndParent = static_cast<HWND>(GetHWND());
    dialog.dwFlags = TDF_ENABLE_HYPERLINKS | TDF_USE_HICON_MAIN | TDF_ALLOW_DIALOG_CANCELLATION |
                     TDF_POSITION_RELATIVE_TO_WINDOW;
    dialog.dwCommonButtons = TDCBF_OK_BUTTON;
    dialog.pszWindowTitle = title.wc_str();
    dialog.hMainIcon = static_cast<HICON>(icon.GetHICON());
    dialog.pszMainInstruction = heading.wc_str();
    dialog.pszContent = content.wc_str();
    dialog.pfCallback = AboutCallback;
    TaskDialogIndirect(&dialog, nullptr, nullptr, nullptr);
#else
    wxDialog dialog(this, wxID_ANY, title);
    auto* body = new wxBoxSizer(wxHORIZONTAL);
    body->Add(new wxStaticBitmap(&dialog, wxID_ANY, AppBitmap(dialog.FromDIP(48))), 0, wxALL, dialog.FromDIP(12));

    auto* text = new wxBoxSizer(wxVERTICAL);
    auto* headingText = new wxStaticText(&dialog, wxID_ANY, heading);
    headingText->SetFont(dialog.GetFont().Bold().Scaled(1.3f));
    text->Add(headingText, 0, wxBOTTOM, dialog.FromDIP(8));
    text->Add(new wxStaticText(&dialog, wxID_ANY, blurb), 0, wxBOTTOM, dialog.FromDIP(12));
    text->Add(new wxStaticText(&dialog, wxID_ANY, "Author: Krzysztof Kania"));
    AddLink(&dialog, text, "Website:", "kkania.com", WEBSITE);
    AddLink(&dialog, text, "Support:", "buymeacoffee.com/krzysztofkania", SUPPORT);
    body->Add(text, 1, wxTOP | wxRIGHT | wxBOTTOM, dialog.FromDIP(12));

    auto* all = new wxBoxSizer(wxVERTICAL);
    all->Add(body, 1, wxEXPAND);
    all->Add(dialog.CreateStdDialogButtonSizer(wxOK), 0, wxEXPAND | wxALL, dialog.FromDIP(8));
    dialog.SetSizerAndFit(all);
    dialog.CentreOnParent();
    dialog.ShowModal();
#endif
}
