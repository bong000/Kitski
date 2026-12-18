#pragma once
// The helper sees only a 320px RGB proxy. Preserve full resolution and existing alpha.
static Pic removeBackground(Pic pic){
    vector<BYTE> mask;DWORD status=1;
    Vision::paddle(pic,&status,nullptr,&mask);
    require(!status&&mask.size()==320*320,status==8?L"No distinct foreground found.":L"Background removal failed. Check Oryn.OCR and the U2-Net model.");
    int w=pic->GetWidth(),h=pic->GetHeight();
    auto out=canvas(w,h);
    {Graphics g(out.get());g.SetCompositingMode(CompositingModeSourceCopy);g.DrawImage(pic.get(),0,0,w,h);}
    BitmapData data{};Rect area(0,0,w,h);
    require(out->LockBits(&area,ImageLockModeRead|ImageLockModeWrite,PixelFormat32bppARGB,&data)==Ok,L"Cannot edit pixels.");
    for(int y=0;y<h;y++){
        float sy=clamp((y+.5f)*320/h-.5f,0.f,319.f);int row=int(sy);
        auto u=&mask[row*320],v=&mask[min(319,row+1)*320];
        float fy=sy-row;
        auto dst=(BYTE*)data.Scan0+y*data.Stride;
        for(int x=0;x<w;x++){
            float sx=clamp((x+.5f)*320/w-.5f,0.f,319.f);int a=int(sx),b=min(a+1,319);
            float fx=sx-a;
            float m=((u[a]*(1-fx)+u[b]*fx)*(1-fy)+(v[a]*(1-fx)+v[b]*fx)*fy);
            auto pixel=dst+x*4;pixel[3]=BYTE(pixel[3]*clamp((m-7)/241.f,0.f,1.f)+.5f);
            if(!pixel[3])pixel[0]=pixel[1]=pixel[2]=0;
        }
    }
    out->UnlockBits(&data);return out;
}
