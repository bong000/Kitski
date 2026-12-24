#pragma once
namespace WindowsSettings {
// Only destinations in this table can be opened. Search text is never executed.
struct Page {const wchar_t *title,*target,*aliases;};
inline constexpr Page pages[]={
    {L"Windows Settings",L"ms-settings:",L"windows preferences system settings"},
    {L"Control Panel",L"control.exe",L"classic control panel"},
    {L"Display settings",L"ms-settings:display",L"resolution scaling scale dpi brightness monitors hdr"},
    {L"Advanced display",L"ms-settings:display-advanced",L"refresh rate hz monitor"},
    {L"Bluetooth & devices",L"ms-settings:bluetooth",L"pair headphones wireless devices"},
    {L"Wi-Fi",L"ms-settings:network-wifi",L"wifi wireless internet"},
    {L"Network & internet",L"ms-settings:network-status",L"network settings ethernet connection"},
    {L"VPN",L"ms-settings:network-vpn",L"virtual private network"},
    {L"Mobile hotspot",L"ms-settings:network-mobilehotspot",L"share internet"},
    {L"Network proxy",L"ms-settings:network-proxy",L"proxy server"},
    {L"Sound settings",L"ms-settings:sound",L"audio speaker microphone input output volume"},
    {L"Volume mixer",L"ms-settings:apps-volume",L"per app audio"},
    {L"Windows Update",L"ms-settings:windowsupdate",L"updates"},
    {L"Update history",L"ms-settings:windowsupdate-history",L"installed updates"},
    {L"Windows Security",L"ms-settings:windowsdefender",L"antivirus defender firewall"},
    {L"Installed apps",L"ms-settings:appsfeatures",L"uninstall remove programs applications add or remove programs"},
    {L"Default apps",L"ms-settings:defaultapps",L"file associations browser"},
    {L"Startup apps",L"ms-settings:startupapps",L"launch login"},
    {L"Optional features",L"ms-settings:optionalfeatures",L"windows components"},
    {L"Power & sleep",L"ms-settings:powersleep",L"battery timeout screen power mode"},
    {L"Battery usage",L"ms-settings:batterysaver-usagedetails",L"power consumption"},
    {L"Storage settings",L"ms-settings:storagesense",L"disk space temporary files cleanup"},
    {L"Notifications",L"ms-settings:notifications",L"alerts do not disturb"},
    {L"Taskbar",L"ms-settings:taskbar",L"task bar tray"},
    {L"Start menu",L"ms-settings:personalization-start",L"pinned apps"},
    {L"Desktop background",L"ms-settings:personalization-background",L"wallpaper"},
    {L"Colours",L"ms-settings:colors",L"colors accent dark mode light mode"},
    {L"Themes",L"ms-settings:themes",L"personalisation personalization"},
    {L"Lock screen",L"ms-settings:lockscreen",L"wallpaper"},
    {L"Mouse settings",L"ms-settings:mousetouchpad",L"pointer speed buttons cursor"},
    {L"Touchpad",L"ms-settings:devices-touchpad",L"trackpad gestures"},
    {L"Keyboard settings",L"ms-settings:typing",L"typing autocorrect spelling"},
    {L"Printers & scanners",L"ms-settings:printers",L"printer scanner"},
    {L"Date & time",L"ms-settings:dateandtime",L"clock timezone time zone"},
    {L"Language & region",L"ms-settings:regionlanguage",L"language keyboard layout"},
    {L"Accounts",L"ms-settings:yourinfo",L"profile user account"},
    {L"Sign-in options",L"ms-settings:signinoptions",L"password pin windows hello fingerprint"},
    {L"Windows clipboard",L"ms-settings:clipboard",L"clipboard history sync"},
    {L"About this PC",L"ms-settings:about",L"system information specifications computer name ram"},
    {L"Privacy settings",L"ms-settings:privacy",L"permissions"},
    {L"Camera permissions",L"ms-settings:privacy-webcam",L"privacy webcam"},
    {L"Microphone permissions",L"ms-settings:privacy-microphone",L"privacy mic"},
    {L"Graphics settings",L"ms-settings:display-advancedgraphics",L"gpu high performance"},
    {L"Night light",L"ms-settings:nightlight",L"blue light"},
    {L"Game Mode",L"ms-settings:gaming-gamemode",L"gaming"},
    {L"Multitasking",L"ms-settings:multitasking",L"snap windows desktops"},
    {L"Accessibility effects",L"ms-settings:easeofaccess-visualeffects",L"animation transparency visual effects"},
    {L"Accessibility keyboard",L"ms-settings:easeofaccess-keyboard",L"sticky keys filter keys"},
    {L"Remote Desktop",L"ms-settings:remotedesktop",L"rdp"},
    {L"Recovery",L"ms-settings:recovery",L"reset pc"},
    {L"Activation",L"ms-settings:activation",L"product key"},
    {L"Device Manager",L"devmgmt.msc",L"hardware drivers"},
    {L"Disk Management",L"diskmgmt.msc",L"partitions volumes"},
    {L"Power Options",L"powercfg.cpl",L"power plan"},
    {L"Network Connections",L"ncpa.cpl",L"adapter settings"},
    {L"Programs and Features",L"appwiz.cpl",L"uninstall control panel"},
    {L"Sound control panel",L"mmsys.cpl",L"playback recording devices"},
    {L"System Properties",L"sysdm.cpl",L"advanced environment variables"},
    {L"Services",L"services.msc",L"system services"},
    {L"Task Manager",L"Taskmgr.exe",L"processes performance"},
    {L"Event Viewer",L"eventvwr.msc",L"logs"},
};
inline bool open(const Page& page){
    wstring path=page.target;
    if(path.rfind(L"ms-settings:",0)!=0){
        wchar_t dir[MAX_PATH];
        auto length=GetSystemDirectoryW(dir,MAX_PATH);
        if(!length||length>=MAX_PATH)return false;
        path=wstring(dir)+L"\\"+path;
    }
    return (INT_PTR)ShellExecuteW(nullptr,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL)>32;
}
}
