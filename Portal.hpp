#pragma once
// Both ends refer to the same file paths. Dragging out copies; dropping never moves sources.
struct Portal{
    struct Edge:ToolView{
        Portal* owner=nullptr;Point start;bool pressed=false;
        Str toolName(int id)override{
            if(id==1)return L"Previous file";if(id==2)return L"Next file";
            if(id==3)return L"Copy all";if(id==4)return L"Close portal";
            return {};
        }
        void close()override{owner->finished=true;}
        void draw(Graphics& g)override{
            auto& files=owner->paths;
            if(files.empty()){
                text(g,L"Portal",{12,8,W-58,32},15,ink,true);
                Pen pen(tint,2);g.DrawLine(&pen,22,60,W-24,60);g.DrawLine(&pen,W-33,52,W-24,60);g.DrawLine(&pen,W-33,68,W-24,60);
            }else{
                auto& p=files[owner->index];
                text(g,p.filename().wstring(),{10,3,W-50,40},14,ink,true);
                toolChip(*this,g,1,80,{6,44,30,32},false,3);
                text(g,to_wstring(owner->index+1)+L" of "+to_wstring(files.size()),{38,44,68,32},13,muted,false,true);
                toolChip(*this,g,2,81,{110,44,30,32},false,3);
                toolChip(*this,g,3,22,{W-42,44,32,32},false,3);
            }
            toolChip(*this,g,4,44,{W-42,7,32,32},false,3);
        }
        void click(int id)override{
            int n=owner->paths.size();if(id==4){close();return;}if(!n)return;
            if(id==3)copyFiles(h,owner->paths);
            if(id==1||id==2){owner->index=(owner->index+n+(id==1?-1:1))%n;owner->refresh();}
        }
        LRESULT message(UINT m,WPARAM w,LPARAM l)override{
            track(m,l,w);
            if(m==WM_DROPFILES){
                auto drop=(HDROP)w;Items files;
                for(UINT i=0;i<DragQueryFileW(drop,UINT(-1),nullptr,0);i++){
                    Str f(DragQueryFileW(drop,i,nullptr,0)+1,0);DragQueryFileW(drop,i,f.data(),f.size());f.pop_back();files.emplace_back(f);
                }
                DragFinish(drop);owner->add(files);return 0;
            }
            Point p(GET_X_LPARAM(l),GET_Y_LPARAM(l));
            if(m==WM_LBUTTONDOWN&&hit(p.X,p.Y)<0){start=p;pressed=true;SetCapture(h);}
            if(m==WM_LBUTTONUP&&pressed){pressed=false;ReleaseCapture();return 0;}
            if(m==WM_MOUSEMOVE&&pressed&&(w&MK_LBUTTON)&&!owner->paths.empty()&&hypot(p.X-start.X,p.Y-start.Y)>4){
                pressed=false;ReleaseCapture();dragPath(owner->paths[owner->index]);return 0;
            }
            if(m==WM_MOUSEWHEEL){click(GET_WHEEL_DELTA_WPARAM(w)>0?1:2);return 0;}
            return View::message(m,w,l);
        }
    };
    bool finished=false;Items paths;int index=0;vector<unique_ptr<Edge>> ends;
    inline static Portal* current=nullptr;
    void refresh(){for(auto& e:ends)e->repaint();}
    void add(const Items& files){
        for(auto& p:files)if(find(paths.begin(),paths.end(),p)==paths.end()){index=int(paths.size());paths.push_back(p);}
        refresh();
    }
    static BOOL CALLBACK monitor(HMONITOR mon,HDC,LPRECT,LPARAM context){
        MONITORINFO info{sizeof info};GetMonitorInfoW(mon,&info);
        ((vector<RECT>*)context)->push_back(info.rcWork);return TRUE;
    }
    static void open(Items files,HWND target){
        if(current){current->add(files);for(auto& e:current->ends){followDesktop(e->h,target);ShowWindow(e->h,SW_SHOWNOACTIVATE);}return;}
        Portal group;group.add(files);
        vector<RECT> displays;EnumDisplayMonitors(nullptr,nullptr,monitor,(LPARAM)&displays);
        for(auto r:displays)for(int side:{0,1}){
            auto e=make_unique<Edge>();e->owner=&group;e->create(L"Oryn Portal",188,82,true,side?r.right-196:r.left+8,(r.top+r.bottom-82)/2);
            DragAcceptFiles(e->h,TRUE);SetWindowRgn(e->h,CreateRoundRectRgn(0,0,189,83,14,14),FALSE);
            ShowWindow(e->h,SW_SHOWNOACTIVATE);group.ends.push_back(std::move(e));
        }
        current=&group;MSG m;
        while(!group.finished&&!quitting&&GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}
        current=nullptr;
    }
};
static Path captureWorkspace(Path dir){
    ClipEntry item;require(item.read(workspace->h),L"Copy a screenshot or text first.");
    return saveClip(item,dir,item.thumb?L".png":L".txt");
}
