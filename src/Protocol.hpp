#pragma once
// Shared tray/tool ABI. Values are persisted or sent between processes; append, never reorder.
namespace Protocol {
enum Message : UINT {Tray=WM_APP+1, Ready, Request, State, Control,
    NoteCommand=WM_APP+2, DropAction=WM_APP+6, PrimeRing=WM_APP+7,
    Deliver=WM_APP+9, ShellResult=WM_APP+10, ConversionDone=WM_APP+14,
    SetupDone=WM_APP+21, ToggleInk=WM_APP+25, HistoryChanged=WM_APP+43,
    HistoryToggle=WM_APP+44, TileReady=WM_APP+65, TranslationDone=WM_APP+69,
    CaptureAction=WM_APP+77, TimerUpdate=WM_APP+81, MediaUpdate=WM_APP+109,
    MediaPulse=WM_APP+110, RecordingUpdate=WM_APP+141, PeekWheel=WM_APP+143,

    RefreshTheme=WM_APP+98, NotesClosed=WM_APP+124, ImportNote, MusicSettings=WM_APP+144, ScrubReady=WM_APP+145,
    DownloadFinished=WM_APP+180,CompressionState};
enum Command : int {Ring=1,Shelf=2,Look=3,Drag=4,Browse=5,Tools=6,Quit=7,Pause=8,Timer=9,Awake=10,
    Dispatch=11,Capture=12,Picker=13,LiveInk=14,Convert=15,History=16,ClearHistory=17,Clipboard=18,
    Ruler=19,Smart=20,CleanLinks=23,Compress=24,Packs=25,Translate=26,
    SelectionHints=27,Appearance=28,Customize=29,
    ReadScreen=30,ReadQR=31,Present=33,Magnify=34,Spotlight=35,Laser=36,Board=37,FadeInk=38,Record=39,StopRecording=40,
    Music=49,Notes=50,Peek=51,Mixer=52,PinPeek=53,Shortcuts=54,BrowserRing=55,BaseCurrency=56,Settings=57,HistoryTest=91};
}
