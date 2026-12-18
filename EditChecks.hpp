#pragma once
static int editChecks(){
    auto dir=home/L"checks";fs::create_directories(dir);ofstream log(dir/L"editor.log");
    try{
        Temp tmp;
        auto object=canvas(640,480);
        {Graphics g(object.get());g.Clear(Color(255,215,226,240));g.SetSmoothingMode(SmoothingModeAntiAlias);
        LinearGradientBrush ball(Point(190,130),Point(420,320),Color(255,255,166,63),Color(255,160,30,4));
        g.FillEllipse(&ball,178,98,284,284);}
        auto source=tmp.root/L"shape.png";savePic(object,source);
        Conversion job;job.op=L"Cutout";job.files={source};
        auto start=GetTickCount64();job.process();log<<"Cutout ms: "<<GetTickCount64()-start<<endl;
        auto result=load(job.outputs.front().temp);
        Color edge,center;result->GetPixel(5,5,&edge);result->GetPixel(320,240,&center);
        log<<"Alpha corner "<<int(edge.GetA())<<" center "<<int(center.GetA())<<endl;
        require(edge.GetA()<40&&center.GetA()>205,L"Mask failed.");
        auto saveView=[&](View& view,int w,int h,Str file){
            view.W=w;view.H=h;auto image=canvas(w,h);
            {Graphics g(image.get());g.Clear(bg);g.SetSmoothingMode(SmoothingModeAntiAlias);
            g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);view.draw(g);}
            savePic(image,dir/file);
        };
        ConvertPanel panel;panel.done=true;panel.job.op=L"Cutout";panel.job.outputs=job.outputs;panel.preview();
        saveView(panel,688,342,L"Background.png");
        auto file=tmp.root/L"signature.test";SignPad a;a.restore(file);
        {Graphics g(a.sig.get());g.Clear(Color(0,0,0,0));Pen pen(Color::Black,9);g.DrawLine(&pen,80,140,780,140);g.DrawEllipse(&pen,280,35,185,185);}
        a.marked=true;a.save();
        SignPad b;b.restore(file);require(b.marked&&b.saved,L"Saved signature failed");
        Color c;b.sig->GetPixel(400,140,&c);require(c.GetA()>200,L"Signature pixels");
        b.sig->GetPixel(0,0,&c);require(!c.GetA(),L"Signature alpha");
        saveView(b,470,268,L"SavedSignature.png");
        auto scan=canvas(600,150);
        {Graphics g(scan.get());g.Clear(Color::White);Pen pen(Color(255,15,30,85),12);g.DrawLine(&pen,40,75,560,75);}
        auto png=tmp.root/L"scan.png";savePic(scan,png);
        b.click(1);require(!b.marked&&b.saved,L"Clear removed saved file");
        b.importImage(png);b.sig->GetPixel(430,90,&c);require(!c.GetA(),L"Paper not transparent");
        b.sig->GetPixel(430,140,&c);require(c.GetA()>200&&c.GetB()>c.GetR(),L"Imported stroke failed");
        b.click(7);require(b.marked&&!b.dirty,L"Undo failed");
        b.importImage(png);b.save();SignPad fresh;fresh.restore(file);
        fresh.sig->GetPixel(430,140,&c);require(fresh.marked&&c.GetB()>c.GetR(),L"Replacement not saved");
        auto pdf=tmp.root/L"two.pdf";
        require(SignPad::supported({pdf})&&!SignPad::supported({pdf,png}),L"Sign target filtering");
        {PDF::Doc doc;auto blank=canvas(600,800);{Graphics g(blank.get());g.Clear(Color::White);}
        doc.insert(blank);doc.insert(blank);doc.save(pdf);}
        Conversion doc;doc.op=L"Sign";doc.files={pdf};doc.signature=b.sig;doc.stamps[pdf]={0,.25,.4,.5};doc.process();
        PDF::Doc check(doc.outputs.front().temp);require(check.count()==2,L"Page count changed");
        auto first=check.render(0,800),second=check.render(1,800);
        first->GetPixel(300,369,&c);log<<"First page ink "<<int(c.GetR())<<endl;require(c.GetR()<110,L"Signature position");
        second->GetPixel(300,369,&c);require(c.GetR()>230,L"Wrong page");
        Conversion photo;photo.op=L"Sign";photo.signature=b.sig;photo.files={source};photo.stamps[source]={0,.25,.25,.5};photo.process();
        require(fs::file_size(photo.outputs[0].temp)>0,L"Image signature");
        b.click(4);require(!fs::exists(file)&&!b.marked,L"Delete signature");
        log<<"Save, restore, delete, PDF placement and image signing passed"<<endl;
        return 0;
    }catch(Str& e){log<<utf8(e)<<endl;return 1;}catch(...){log<<"Unexpected test error";return 2;}
}
