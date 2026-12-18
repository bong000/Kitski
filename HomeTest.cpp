// Two-process persistence test with an isolated registry root. No real Orbit preferences.
#include "Orbit.cpp"
int wmain(int argc,wchar_t** argv){
    if(argc!=3||wcsncmp(argv[1],L"Software\\OrbitHomeTest-",23))return 1;
    HKEY root=nullptr;
    if(RegOpenKeyExW(HKEY_CURRENT_USER,argv[1],0,KEY_ALL_ACCESS,&root))return 2;
    if(RegOverridePredefKey(HKEY_CURRENT_USER,root))return 3;
    Home::Layout example=Home::defaults;
    Home::assign(example,0,8);Home::assign(example,2,4);
    if(!wcscmp(argv[2],L"write")){
        if(!Home::save(example))return 4;
    }else{
        Home::load();
        if(Home::current!=example)return 5;
        for(auto k:{L"Quick tools",L"Browser"}){
            menu(kind=k);
            if(actions[0]!=L"Compress"||actions[2]!=L"Clipboard"||actions[4]!=L"Annotate")return 6;
            menu(L"Tools");if(std::find(actions.begin(),actions.end(),L"Compress")!=actions.end())return 7;
        }
        files={L"file.pdf"};menu(kind=L"PDF");if(actions[0]!=L"Universal")return 8;
        files={L"image.png"};menu(kind=L"Images");if(actions[0]!=L"Universal")return 9;
        for(int slot=0;slot<8;slot++)for(int id=0;id<_countof(Home::catalog);id++){
            auto test=example;Home::assign(test,slot,id);
            if(!Home::valid(test)||test[slot]!=id)return 10;
        }
        example[0]=example[1];if(Home::save(example))return 11;
        if(!Home::save(Home::defaults))return 12;
    }
    RegOverridePredefKey(HKEY_CURRENT_USER,nullptr);RegCloseKey(root);
    return 0;
}
