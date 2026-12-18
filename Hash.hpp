#pragma once
static Str hashFile(Path f){
    BCRYPT_ALG_HANDLE alg{};BCRYPT_HASH_HANDLE hash{};BYTE digest[32];vector<BYTE> buffer(65536);
    ifstream input(f,ios::binary);require(bool(input),L"Cannot open selected file.");
    require(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)==0,L"SHA256 unavailable.");
    bool ok=BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0)==0;
    while(input&&ok&&!cancelled){
        input.read((char*)buffer.data(),buffer.size());
        if(input.gcount())ok=!BCryptHashData(hash,buffer.data(),ULONG(input.gcount()),0);
    }
    ok=ok&&input.eof()&&!BCryptFinishHash(hash,digest,32,0);
    if(hash)BCryptDestroyHash(hash);BCryptCloseAlgorithmProvider(alg,0);checkpoint();
    require(ok,L"SHA256 read failed.");
    wostringstream s;for(BYTE c:digest)s<<hex<<setfill(L'0')<<setw(2)<<int(c);return s.str();
}
