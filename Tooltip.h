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
inline Pixels tooltipCrop(HWND game,float k,float y,bool screen=false,int dx=0,int dy=0){
    RECT bounds{};
    int left=int((475+dx)*k),top=std::max(0,int((y-112+dy)*k));
    int w=int(662*k),h=int(238*k);
    if(!game || game!=GetForegroundWindow() || !GetClientRect(game,&bounds) ||
       left+w>bounds.right || top+h>bounds.bottom || w<1 || h<1)return {};
    Pixels image{w,h,std::vector<uint8_t>(size_t(w)*h)};
    BITMAPINFO info{};
    auto& header=info.bmiHeader;
    header.biSize=sizeof(header);header.biWidth=w;header.biHeight=-h;
    header.biPlanes=1;header.biBitCount=32;
    HWND source=game;
    if(screen){
        // Use the same small region in monitor coordinates for composited games.
        POINT p{left,top};
        if(!ClientToScreen(game,&p))return {};
        for(int i:{0,w/2,w-1})for(int j:{0,h/2,h-1}){
            HWND at=WindowFromPoint({p.x+i,p.y+j});
            if(!at || GetAncestor(at,GA_ROOT)!=game)return {};
        }
        left=p.x;top=p.y;source=nullptr;
    }
    auto dc=GetDC(source);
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
    ReleaseDC(source,dc);
    if(!ok || game!=GetForegroundWindow())return {};
    return image;
}
struct Reading {std::string item,message;};
inline Reading parseLines(const std::vector<std::string>& lines){
    bool heading=false;
    for(auto& text:lines){
        auto key=lower(text);
        if(key.find("reliquary")!=std::string::npos || key.find("uniques vault")!=std::string::npos)
            heading=true;
    }
    for(size_t i=0;i<lines.size();++i){
        auto text=lines[i];
        auto key=lower(text);
        auto pos=key.find("unique item");
        if(pos!=std::string::npos)pos+=11;
        else if(heading && key.find("contains")!=std::string::npos && key.find(':')!=std::string::npos)
            pos=key.find(':')+1;
        else continue;
        auto item=clean(text.substr(pos));
        if(!item.empty() && (item.front()==':' || item.front()==';'))item=clean(item.substr(1));
        if(item.empty() && i+1<lines.size())item=clean(lines[i+1]);
        auto end=lower(item).find("room destabil");
        if(end!=std::string::npos)item=clean(item.substr(0,end));
        if(item.size()>1 && item.size()<90 && !lower(item).starts_with("room "))
            return {item,"Windows OCR read "+item};
    }
    if(lines.empty())return {"","No text detected in tooltip region"};
    return {"",heading?"Vault visible, reward line unreadable":"Text found, no vault heading or reward"};
}
inline Reading recognize(Pixels image) noexcept {
    using namespace winrt::Windows;
    using namespace Graphics::Imaging;
    try{
        auto [lo,hi]=std::minmax_element(image.data.begin(),image.data.end());
        if(lo==image.data.end() || *hi-*lo<16)return {"","Blank tooltip region"};
        winrt::init_apartment();
        struct End { ~End(){winrt::uninit_apartment();} } end;
        auto engine=Media::Ocr::OcrEngine::TryCreateFromLanguage(Globalization::Language(L"en-US"));
        if(!engine)return {"","English Windows OCR unavailable"};
        Storage::Streams::DataWriter writer;
        writer.WriteBytes(image.data);
        auto bmp=SoftwareBitmap::CreateCopyFromBuffer(writer.DetachBuffer(),
            BitmapPixelFormat::Gray8,image.width,image.height);
        auto results=engine.RecognizeAsync(bmp).get();
        std::vector<std::string> lines;
        for(auto line:results.Lines())lines.push_back(clean(winrt::to_string(line.Text())));
        return parseLines(lines);
    }catch(...){return {"","Windows OCR unavailable"};}
}
}
