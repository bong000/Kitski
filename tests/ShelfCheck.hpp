#pragma once
static int shelfCheck(){
    ofstream log(home/L"shelf-check.log");
    try{
        Temp work;Shelf view;view.save=work.root/L"shelf.txt";
        view.paths={L"Photos/Coast.png",L"Documents/Brief.pdf"};view.persist();
        ShelfLink item{L"https://example.org/guides/typography?utm_medium=share",L"Typography on the web"};
        auto data=linkData(item.url);
        FORMATETC fmt{CF_UNICODETEXT,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
        require(data&&data->QueryGetData(&fmt)==S_OK,L"Drag link");
        view.addLink(item);
        view.addLink({L"https://example.com/field-notes",L"Field notes"});
        view.addLink(item);
        require(view.paths.size()==4&&view.links.entries.size()==2,L"Deduplicate");
        require(view.links.entries.at(view.paths.front()).url==item.url,L"Recency");
        require(readText(view.save).find(L"example")==Str::npos,L"File privacy");
        require(OrbitLinks::cleanURL(item.url)==L"https://example.org/guides/typography",L"Clean");
        view.W=Shelf::shelfWidth;view.H=view.preferredHeight();view.hover=100;
        auto picture=canvas(view.W,view.H);
        {Graphics g(picture.get());g.Clear(bg);g.SetSmoothingMode(SmoothingModeAntiAlias);view.draw(g);}
        savePic(picture,home/L"shelf-check.png");
        require(view.toolName(100).find(L"/guides/typography")!=Str::npos,L"Preview");
        view.filter(L"TYPO");require(view.rows().size()==1,L"Filter");
        view.switchShelf();view.addLink({L"https://temp.example.com/",L"Temporary"});
        view.switchShelf();ShelfLinks check;
        auto saved=check.load(view.linkFile());
        require(saved.size()==2&&check.entries.at(saved[0]).title==item.title,L"Restore");
        view.removeRows({view.paths.front()});require(view.paths.size()==3,L"Remove");
        view.removeRows(view.paths);require(!fs::exists(view.linkFile())&&view.other.size()==1,L"Clear");
        for(auto url:{L"file:///C:/folder",L"javascript:alert(1)",L"https://u:p@test.org",L"https://example.org\nanother"}){
            try{view.addLink({url,{}});return 2;}catch(const Str&){}
        }
        log<<"Shelf checks passed";return 0;
    }catch(const Str& error){log<<utf8(error);return 1;}catch(...){return 3;}
}
