#pragma once
struct SubjectPoints {int x,y,excludeX=-1,excludeY=-1;};
struct OCRData{
    int width,height,count;
    struct Line{int x,y,w,h;wchar_t text[512];} lines[512];
    unsigned char* pixels(){return (unsigned char*)(this+1);}
};

