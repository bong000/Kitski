#pragma once
namespace BrowserPage {
struct Page {
    ShelfLink link;
    Str selection;
    bool secret=false;
};
static Str address(IUIAutomationElement* element,bool toolbar=false){
    VARIANT value{};Str url;
    if(SUCCEEDED(element->GetCurrentPropertyValue(UIA_ValueValuePropertyId,&value))&&value.vt==VT_BSTR&&value.bstrVal)
        url.assign(value.bstrVal,SysStringLen(value.bstrVal));
    VariantClear(&value);
    if(toolbar&&!url.empty()&&!OrbitLinks::valid(url)&&url.find(L"://")==Str::npos){
        auto host=url.substr(0,url.find_first_of(L"/?#"));
        auto name=host.substr(0,host.find(L':'));
        if(name==L"localhost"||name==L"127.0.0.1")url=L"http://"+url;
        else if(name.find(L'.')!=Str::npos&&name.front()!=L'.'&&name.back()!=L'.')url=L"https://"+url;
    }
    return OrbitLinks::valid(url)?url:Str{};
}
// Some browsers expose the address only through their toolbar. Restrict the
// fallback to known address controls, never an arbitrary editable field.
static Str toolbarAddress(IUIAutomation* client,IUIAutomationElement* root){
    ComPtr<IUIAutomationCondition> ids;
    for(auto id:{L"OmniboxViewViews",L"view_1012",L"view_1017",L"urlbar-input",L"addressEditBox",L"urlbar"}){
        VARIANT v{};v.vt=VT_BSTR;v.bstrVal=SysAllocString(id);
        ComPtr<IUIAutomationCondition> one;
        auto property=!wcscmp(id,L"OmniboxViewViews")?UIA_ClassNamePropertyId:UIA_AutomationIdPropertyId;
        auto hr=client->CreatePropertyCondition(property,v,&one);
        VariantClear(&v);
        if(FAILED(hr))continue;
        if(!ids){ids=one;continue;}
        ComPtr<IUIAutomationCondition> joined;
        if(SUCCEEDED(client->CreateOrCondition(ids.Get(),one.Get(),&joined)))ids=joined;
    }
    ComPtr<IUIAutomationElement> field;
    if(!ids||FAILED(root->FindFirst(TreeScope_Descendants,ids.Get(),&field))||!field)return {};
    BOOL offscreen=TRUE,secret=TRUE;
    if(FAILED(field->get_CurrentIsOffscreen(&offscreen))||offscreen||
       FAILED(field->get_CurrentIsPassword(&secret))||secret)return {};
    ComPtr<IUIAutomationTreeWalker> walker;
    if(FAILED(client->get_ControlViewWalker(&walker))||!walker)return {};
    auto node=field;
    for(int depth=0;depth<20;++depth){
        CONTROLTYPEID type=0;
        if(FAILED(node->get_CurrentControlType(&type))||type==UIA_DocumentControlTypeId)return {};
        BOOL same=FALSE;
        if(FAILED(client->CompareElements(node.Get(),root,&same)))return {};
        if(same)return address(field.Get(),true);
        ComPtr<IUIAutomationElement> parent;
        if(FAILED(walker->GetParentElement(node.Get(),&parent))||!parent)return {};
        node=parent;
    }
    return {};
}
static Page documentPage(HWND target,Page page){
    ComPtr<IUIAutomation> client;
    ComPtr<IUIAutomationElement> root;
    if(FAILED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&client)))||
       FAILED(client->ElementFromHandle(target,&root))||!root)return page;

    ComPtr<IUIAutomationElement> focused;
    client->GetFocusedElement(&focused);
    // Ask for the visible document, never scan the page's text fields.
    VARIANT type{},visible{};type.vt=VT_I4;type.lVal=UIA_DocumentControlTypeId;
    visible.vt=VT_BOOL;visible.boolVal=VARIANT_FALSE;
    ComPtr<IUIAutomationCondition> document,shown,both;
    ComPtr<IUIAutomationElement> doc;
    if(SUCCEEDED(client->CreatePropertyCondition(UIA_ControlTypePropertyId,type,&document))&&
       SUCCEEDED(client->CreatePropertyCondition(UIA_IsOffscreenPropertyId,visible,&shown))&&
       SUCCEEDED(client->CreateAndCondition(document.Get(),shown.Get(),&both))&&
       SUCCEEDED(root->FindFirst(TreeScope_Descendants,both.Get(),&doc))&&doc){
        page.link.url=address(doc.Get());
        BSTR title=nullptr;
        if(SUCCEEDED(doc->get_CurrentName(&title))&&title){
            page.link.title.assign(title,min(256u,SysStringLen(title)));SysFreeString(title);
        }
    }
    if(page.link.url.empty())page.link.url=toolbarAddress(client.Get(),root.Get());
    return page;
}
static Page read(HWND target,bool clip){
    Page page;
    if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return page;
    struct Finish{~Finish(){CoUninitialize();}} finish;
    // The ring can still own focus for the first compositor frame.
    for(int i=0;i<12&&GetForegroundWindow()!=target&&IsWindow(target);++i)Sleep(10);
    if(GetForegroundWindow()!=target)return page;
    if(clip){
        page.selection=highlightedText(target,&page.secret);
        if(page.secret||GetForegroundWindow()!=target)return page;
    }
    return documentPage(target,std::move(page));
}
static void run(const Str& op,HWND target,HWND sender){
    const bool clip=op==L"WebNote";
    require(target&&IsWindow(target),L"Open the ring over your browser.");
    std::packaged_task<Page()> work([=]{return read(target,clip);});
    auto task=work.get_future();
    thread(std::move(work)).detach();
    Page page;
    if(task.wait_for(chrono::milliseconds(1250))==future_status::ready)page=task.get();
    // Media titles change as playback starts. Never discard an explicit
    // action based on a title change. Discard the data if focus moved.
    if(GetForegroundWindow()!=target)page={};
    wchar_t title[512]{};GetWindowTextW(target,title,512);
    if(clip){
        require(!page.secret,L"");
        if(page.selection.empty())page.selection=Prompt().ask(L"Clip note",L"",true);
        require(!page.selection.empty(),L"");
        require(page.selection.size()<=5000,L"Select up to 5,000 characters.");
    }
    auto& link=page.link;
    if(op==L"WebDownload"){VideoDownload::start(link.url);return;}
    if(link.url.empty()){
        link.url=Prompt().ask(L"Page address",L"");
        link.title.clear();
    }else if(link.title.empty()){
        link.title=title;
        auto at=link.title.rfind(L" - ");if(at!=Str::npos)link.title.resize(at);
        for(auto& c:link.title)if(c<32)c=L' ';
    }
    require(OrbitLinks::valid(link.url),L"Enter an HTTP or HTTPS link.");
    if(op==L"WebSave")parkLink(link);
    else if(op==L"WebCopy")copyText(sender,OrbitLinks::cleanURL(link.url));
    else if(clip)sendToNotes(sender,page.selection+L"\r\n\r\n"+link.label()+L"\r\n"+link.url);
}
}
