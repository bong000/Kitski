#pragma once
static int previewCheck(){
    fs::create_directories(home/L"checks");
    ofstream log(home/L"checks/preview.log");
    try{
        Temp tmp;
        Path path=tmp.root/L"sample.pdf";
        {PDF::Doc doc;auto page=canvas(600,800);
            {Graphics g(page.get());g.Clear(Color::White);SolidBrush b(Color(255,25,36,60));g.FillRectangle(&b,50,70,500,40);}
            doc.insert(page);doc.save(path);}
        struct Probe:Look{
            ofstream& log;int frames=0,paints=0,mode;
            bool valid=true;
            Probe(ofstream& out,int i):log(out),mode(i){}
            void draw(Graphics& g)override{if(closing)paints++;Look::draw(g);}
            LRESULT message(UINT m,WPARAM w,LPARAM l)override{
                if(m==WM_TIMER&&w==60){
                    KillTimer(h,60);
                    if(mode==2)ShowWindow(h,SW_MAXIMIZE);
                    if(mode==1)click(7);
                    SetTimer(h,61,400,nullptr);
                    return 0;
                }
                if(m==WM_TIMER&&w==61){
                    KillTimer(h,61);
                    valid=pdf&&pic&&(!mode||(mode==1?zoom>1:IsZoomed(h)));
                    SendMessageW(h,mode==1?WM_KEYDOWN:WM_CLOSE,VK_SPACE,0);return 0;
                }
                return Look::message(m,w,l);
            }
            void exitFrame(BYTE alpha)override{
                if(!closing)return;
                BYTE actual=0;
                valid&=GetLayeredWindowAttributes(h,nullptr,&actual,nullptr)&&actual==alpha;
                HRGN shape=CreateRectRgn(0,0,0,0);
                valid&=GetWindowRgn(h,shape)==ERROR;DeleteObject(shape);
                frames++;
                log<<int(alpha)<<" ";
            }
        };
        for(int i=0;i<3;i++){
            Probe v(log,i);v.forceMotion=true;
            v.create(L"Oryn Quick Look test",640,520,false,0,0,true);
            v.pdf=make_unique<PDF::Doc>(path);v.pic=v.pdf->render(0);
            v.show();ShowWindow(v.h,SW_SHOW);SetTimer(v.h,60,300,nullptr);v.loop();
            log<<" mode "<<i<<", frames "<<v.frames<<", redraws "<<v.paints<<", ms "<<chrono::duration<double,milli>(View::Clock::now()-v.started).count()<<endl;
            require(v.valid&&v.finished&&v.frames>=4&&v.paints<=2,L"Preview fade failed");
        }
        return 0;
    }catch(Str& e){log<<utf8(e)<<endl;return 1;}
}
