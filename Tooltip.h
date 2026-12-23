#pragma once
#include <future>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Globalization.h>
#include <winrt/Windows.Graphics.Imaging.h>
#include <winrt/Windows.Media.Ocr.h>
#include <winrt/Windows.Storage.Streams.h>
#pragma comment(lib,"windowsapp.lib")
#pragma comment(lib,"gdi32.lib")

namespace temple {
struct Pixels {
    int width,height;
    std::vector<uint8_t> data;
};
inline Pixels tooltipCrop(HWND game,float k,float y){
    RECT bounds{};
    int left=int(475*k),top=std::max(0,int((y-112)*k));
    int w=int(662*k),h=int(238*k);
    if(!game || game!=GetForegroundWindow() || !GetClientRect(game,&bounds) ||
       left+w>bounds.right || top+h>bounds.bottom || w<1 || h<1)return {};
    Pixels image{w,h,std::vector<uint8_t>(size_t(w)*h)};
    BITMAPINFO info{};
    auto& header=info.bmiHeader;
    header.biSize=sizeof(header);header.biWidth=w;header.biHeight=-h;
    header.biPlanes=1;header.biBitCount=32;
    auto dc=GetDC(game);
    if(!dc)return {};
    auto mem=CreateCompatibleDC(dc);
    void* bits=nullptr;
    auto bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    bool ok=false;
    if(mem && bitmap && bits){
        auto old=SelectObject(mem,bitmap);
        ok=BitBlt(mem,0,0,w,h,dc,left,top,SRCCOPY) && GdiFlush();
        if(ok){
            auto src=static_cast<uint8_t*>(bits);
            for(size_t i=0;i<image.data.size();++i,src+=4)
                image.data[i]=uint8_t(255-std::clamp((int(src[2])-40)*3,0,255));
        }
        SelectObject(mem,old);
    }
    if(bitmap)DeleteObject(bitmap);
    if(mem)DeleteDC(mem);
    ReleaseDC(game,dc);
    if(!ok)return {};
    return image;
}
struct Reading {std::string item,message;};
inline Reading recognize(Pixels image) noexcept {
    using namespace winrt::Windows;
    using namespace Graphics::Imaging;
    try{
        winrt::init_apartment();
        struct End { ~End(){winrt::uninit_apartment();} } end;
        auto engine=Media::Ocr::OcrEngine::TryCreateFromLanguage(Globalization::Language(L"en-US"));
        if(!engine)return {"","English Windows OCR unavailable"};
        Storage::Streams::DataWriter writer;
        writer.WriteBytes(image.data);
        auto bmp=SoftwareBitmap::CreateCopyFromBuffer(writer.DetachBuffer(),
            BitmapPixelFormat::Gray8,image.width,image.height);
        auto results=engine.RecognizeAsync(bmp).get();
        for(auto line:results.Lines()){
            auto text=clean(winrt::to_string(line.Text()));
            auto pos=lower(text).find("unique item");
            if(pos==std::string::npos)continue;
            auto item=clean(text.substr(pos+11));
            if(!item.empty() && (item.front()==':' || item.front()==';'))item=clean(item.substr(1));
            if(!item.empty() && item.size()<90)return {item,"Windows OCR read "+item};
        }
        return {"","Windows OCR could not read the unique item"};
    }catch(...){return {"","Windows OCR unavailable"};}
}
}
