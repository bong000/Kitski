#pragma once
// Shared tray/tool ABI. Values are persisted or sent between processes; append, never reorder.
namespace Protocol {
enum Message : UINT {Tray=WM_APP+1, Ready, Request, State, Control,
    RefreshTheme=WM_APP+98, NotesClosed=WM_APP+124, ImportNote, MusicSettings=WM_APP+144};
enum Command : int {Ring=1,Shelf=2,Look=3,Drag=4,Browse=5,Tools=6,Quit=7,Pause=8,Timer=9,Awake=10,
    Dispatch=11,Capture=12,Picker=13,LiveInk=14,Convert=15,History=16,ClearHistory=17,Clipboard=18,
    Ruler=19,Smart=20,Portal=21,Workspace=22,CleanLinks=23,Compress=24,Packs=25,Translate=26,
    SelectionHints=27,Appearance=28,Customize=29,Record=39,StopRecording=40,
    Music=49,Notes=50,Peek=51,Mixer=52,PinPeek=53,Shortcuts=54,HistoryTest=91};
}
