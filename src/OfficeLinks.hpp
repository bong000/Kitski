#pragma once
#include <msopc.h>
// Inspect OOXML relationships without opening Office. Ordinary clickable links
// are allowed; referenced resources (templates, images, workbooks) are not loaded.
namespace Office {
static void inspectPackage(const Path& source){
    constexpr GUID cls={0x6b2d6ba0,0x9f3e,0x4f27,{0x92,0x0b,0x31,0x3c,0xc4,0x26,0xa3,0x9e}};
    auto check=[](HRESULT hr){require(SUCCEEDED(hr),L"Could not inspect the Office document. Check if it is encrypted or damaged.");};
    ComPtr<IOpcFactory> factory;ComPtr<IStream> stream;ComPtr<IOpcPackage> package;
    check(CoCreateInstance(cls,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)));
    check(SHCreateStreamOnFileEx(source.c_str(),STGM_READ|STGM_SHARE_DENY_WRITE,0,FALSE,nullptr,&stream));
    check(factory->ReadPackageFromStream(stream.Get(),OPC_READ_DEFAULT,&package));
    auto inspect=[&](auto* node){
        ComPtr<IOpcRelationshipSet> links;ComPtr<IOpcRelationshipEnumerator> it;
        check(node->GetRelationshipSet(&links));check(links->GetEnumerator(&it));
        for(BOOL more;;){
            check(it->MoveNext(&more));if(!more)break;
            ComPtr<IOpcRelationship> link;check(it->GetCurrent(&link));
            OPC_URI_TARGET_MODE mode;check(link->GetTargetMode(&mode));
            if(mode!=OPC_URI_TARGET_MODE_EXTERNAL)continue;
            LPWSTR kind=nullptr;check(link->GetRelationshipType(&kind));
            bool hyperlink=kind&&(!wcscmp(kind,L"http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink")||
                !wcscmp(kind,L"http://purl.oclc.org/ooxml/officeDocument/relationships/hyperlink"));
            CoTaskMemFree(kind);
            require(hyperlink,L"This document references external resources. Embed or remove them before converting.");
        }
    };
    inspect(package.Get());
    ComPtr<IOpcPartSet> parts;ComPtr<IOpcPartEnumerator> it;
    check(package->GetPartSet(&parts));check(parts->GetEnumerator(&it));
    for(BOOL more;;){
        check(it->MoveNext(&more));if(!more)break;
        ComPtr<IOpcPart> part;check(it->GetCurrent(&part));inspect(part.Get());
    }
}
}
