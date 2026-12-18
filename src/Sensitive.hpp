#pragma once
// Clear the active bytes even if decoding or parsing exits early.
template<class Buffer> struct ScopedWipe {
    Buffer& data;
    ~ScopedWipe(){
        if(!data.empty())SecureZeroMemory(data.data(),data.size()*sizeof(typename Buffer::value_type));
    }
};
template<class Buffer> ScopedWipe(Buffer&)->ScopedWipe<Buffer>;
