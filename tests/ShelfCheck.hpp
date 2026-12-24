#pragma once
static int shelfCheck(){
    ofstream log(home/L"shelf-check.log");
    try{
        Temp work;Shelf view;view.save=work.root/L"shelf.txt";
        Shelf::Json collections=Shelf::Json::array({{{"name","Private links"},{"links",{"https://example.org"}}}});
        view.storeCollections(collections);
        require(view.collections()==collections&&readText(view.collectionsFile()).find(L"Private links")==Str::npos,L"Protected collections");
        require(Actions::transform(L"red\r\nblue\r\nred",3)==L"red\r\nblue",L"Distinct lines");
        require(Actions::transform(L"  one   \r\n \r\ntwo",2)==L"one\r\ntwo",L"Trim");
        require(Actions::expand(L"https://example.org/?q={query}",L"x & y")==L"https://example.org/?q=x%20%26%20y",L"Quicklink escaping");
        {
            Actions::Editor editor;editor.W=editor.width;editor.H=editor.height;
            auto img=canvas(editor.W,editor.H);
            {Graphics g(img.get());g.Clear(bg);editor.draw(g);}
            savePic(img,home/L"workflow-editor.png");
            auto snapshot=[&](LPCWSTR file){
                editor.hits.clear();{Graphics g(img.get());g.Clear(bg);editor.draw(g);}
                savePic(img,home/file);
            };
            editor.click(21);editor.r.limitMB=2;snapshot(L"workflow-jpg.png");
            require(editor.hit(34,130)==6&&editor.hit(213,130)==15&&editor.hit(355,130)==5,L"JPEG controls");
            editor.slide(5,editor.left);
            require(editor.r.limitMB==1&&editor.r.quality==85,L"Size limit slider");
            editor.click(22);require(editor.lossless()&&!editor.r.limitMB,L"Lossless output");
            snapshot(L"workflow-png.png");
            require(editor.hit(213,130)<0,L"No quality control for PNG");
            editor.click(20);editor.slide(5,editor.right);
            require(editor.hit(175,84)==1&&editor.hit(279,84)==4&&editor.hit(386,84)==9&&editor.hit(336,228)==8&&editor.hit(386,228)==7,L"Workflow actions");
            editor.setValue(1,0);editor.setValue(4,0);editor.click(2);editor.click(3);
            require(editor.r.quality==100&&!editor.r.width&&!editor.r.height&&editor.r.mirror&&editor.r.mono,L"Workflow controls");
            Temp source;Path a=source.root/L"a.png",b=source.root/L"b.png";
            auto red=canvas(120,60);{Graphics g(red.get());g.Clear(Color::Red);}savePic(red,a);fs::copy_file(a,b);
            Conversion c;c.files={a,b};c.op=L"Workflow";c.recipe.width=c.recipe.height=60;c.recipe.mono=true;c.recipe.format=L"PNG";
            c.recipe=Actions::recipe(Actions::recipeData(c.recipe));c.process();
            require(c.outputs.size()==2&&load(a)->GetWidth()==120,L"Workflow preserves originals");
            auto result=load(c.outputs.front().temp);Color pixel;result->GetPixel(20,10,&pixel);
            require(result->GetWidth()==60&&result->GetHeight()==30&&pixel.GetR()==pixel.GetB()&&pixel.GetR()>0,L"Workflow dimensions and grayscale");
            editor.click(9);c.recipe.keepAspect=editor.r.keepAspect;
            auto exact=Actions::recipe(Actions::recipeData(c.recipe));
            Path square=source.root/L"square.png";
            picture(a,square,L"Workflow",L"",{a},&exact);
            auto out=load(square);require(out->GetWidth()==60&&out->GetHeight()==60,L"Exact resolution");
            Actions::Results palette;Actions::swatches(a,palette);
            require(palette.rows.front().first==L"#FF0000",L"Colour palette");
            Transfer task;Actions::Results dup;Actions::duplicates({a,b,a},dup,task);
            require(dup.rows.size()==2,L"Duplicate files");
            Path first=source.root/L"a.txt",second=source.root/L"b.txt";writeText(first,L"abc\ndef");writeText(second,L"abc\nextra\ndef");
            Actions::Results changes;Actions::diff({first,second},changes);
            require(changes.rows.size()==1&&changes.rows[0].first.empty(),L"Text comparison");
        }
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
