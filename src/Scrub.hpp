#pragma once
#include <mfreadwrite.h>
#include <condition_variable>

// Keep one local decoder on the scrub worker, never in the tray. Use FFmpeg
// for large, rotated or unsupported sources and for the final export.
struct ScrubReader{
    ComPtr<IMFSourceReader> reader;
    HMODULE lib=nullptr;
    bool started=false;
    int width=0,height=0,stride=0;
    LONGLONG next=-1;
    static constexpr DWORD stream=MF_SOURCE_READER_FIRST_VIDEO_STREAM;
    ~ScrubReader(){
        reader.Reset();
        if(started)MFShutdown();
        if(lib)FreeLibrary(lib);
    }
    bool open(const Path& path,const CropPlan& plan){
        if(!plan.nativePreview||int64_t(plan.width)*plan.height>2073600)return false;
        lib=LoadLibraryExW(L"mfreadwrite.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!lib||FAILED(MFStartup(MF_VERSION,MFSTARTUP_NOSOCKET)))return false;
        started=true;
        auto create=reinterpret_cast<decltype(&MFCreateSourceReaderFromByteStream)>(GetProcAddress(lib,"MFCreateSourceReaderFromByteStream"));
        ComPtr<IMFAttributes> options;
        ComPtr<IMFByteStream> file;
        ComPtr<IMFMediaType> type;
        if(!create||FAILED(MFCreateFile(MF_ACCESSMODE_READ,MF_OPENMODE_FAIL_IF_NOT_EXIST,MF_FILEFLAGS_NONE,path.c_str(),&file))||
            FAILED(MFCreateAttributes(&options,1))||FAILED(options->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING,TRUE))||
            FAILED(create(file.Get(),options.Get(),&reader))||
            FAILED(reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS,FALSE))||
            FAILED(reader->SetStreamSelection(stream,TRUE))||FAILED(MFCreateMediaType(&type))||
            FAILED(type->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video))||FAILED(type->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_RGB32))||
            FAILED(reader->SetCurrentMediaType(stream,nullptr,type.Get())))return false;
        ComPtr<IMFMediaType> output;
        UINT32 w,h,s;
        if(FAILED(reader->GetCurrentMediaType(stream,&output))||FAILED(MFGetAttributeSize(output.Get(),MF_MT_FRAME_SIZE,&w,&h))||
            int(w)!=plan.width||int(h)!=plan.height||FAILED(output->GetUINT32(MF_MT_DEFAULT_STRIDE,&s)))return false;
        width=w;height=h;stride=int(s);
        return abs(int64_t(stride))>=width*4&&abs(int64_t(stride))*height<=16777216;
    }
    Pic frame(double seconds,const atomic<bool>& stop){
        PROPVARIANT position{};position.vt=VT_I8;position.hVal.QuadPart=llround(seconds*1e7);
        // Adjacent scrubs can continue decoding without a seek to the preceding keyframe.
        if(next<0||position.hVal.QuadPart<next||position.hVal.QuadPart-next>3500000){
            if(FAILED(reader->SetCurrentPosition(GUID_NULL,position)))return {};
        }
        next=-1;
        auto deadline=GetTickCount64()+240;
        for(int i=0;i<240&&!stop&&GetTickCount64()<deadline;++i){
            DWORD flags=0;LONGLONG time=0;
            ComPtr<IMFSample> sample;
            if(FAILED(reader->ReadSample(stream,0,nullptr,&flags,&time,&sample))||
                flags&(MF_SOURCE_READERF_ERROR|MF_SOURCE_READERF_ENDOFSTREAM|MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED))return {};
            if(!sample)continue;
            LONGLONG length=0;sample->GetSampleDuration(&length);
            if(time<0||time>100000000000000LL||length<0||length>100000000000000LL)return {};
            if(time+length<=position.hVal.QuadPart)continue;
            next=time+length;
            ComPtr<IMFMediaBuffer> buffer;BYTE* bytes=nullptr;DWORD count=0;
            auto pic=canvas(width,height);
            if(FAILED(sample->ConvertToContiguousBuffer(&buffer))||FAILED(buffer->Lock(&bytes,nullptr,&count)))return {};
            BitmapData dest;Rect r(0,0,width,height);
            bool valid=count>=DWORD(abs(stride)*height)&&pic->LockBits(&r,ImageLockModeWrite,PixelFormat32bppARGB,&dest)==Ok;
            if(valid){
                for(int y=0;y<height;y++){
                    auto row=reinterpret_cast<DWORD*>((BYTE*)dest.Scan0+y*dest.Stride);
                    memcpy(row,bytes+(stride<0?height-y-1:y)*abs(stride),width*4);
                    for(int x=0;x<width;x++)row[x]|=0xff000000;
                }
                pic->UnlockBits(&dest);
            }
            buffer->Unlock();
            return valid?pic:Pic{};
        }
        return {};
    }
};
