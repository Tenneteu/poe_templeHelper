#include "Temple.h"
#include "Tooltip.h"
#include "imgui/imgui.h"
#pragma comment(lib,"user32.lib")
using namespace temple;
namespace {
struct Helper final:Plugin {
    Rules rules;
    bool useOcr=false;
    int attempts=0,dx=0,dy=0;
    Pixels preview{};
    std::string captureSource;
    void drawPreview(){
        if(preview.data.empty() || !ImGui::CollapsingHeader("Last tooltip crop"))return;
        ImGui::TextWrapped("%s. Held in memory until the console closes.",captureSource.c_str());
        auto dl=ImGui::GetWindowDrawList();
        auto p=ImGui::GetCursorScreenPos();
        constexpr int w=331,h=119;
        ImGui::Dummy({w,h});
        dl->AddRectFilled(p,{p.x+w,p.y+h},IM_COL32_WHITE);
        for(int j=0;j<h;++j){
            int start=-1;
            for(int i=0;i<=w;++i){
                bool ink=i<w && preview.data[(j*preview.height/h)*preview.width+i*preview.width/w]<155;
                if(ink && start<0)start=i;
                if(!ink && start>=0){
                    dl->AddRectFilled({p.x+start,p.y+j},{p.x+i,p.y+j+1},IM_COL32_BLACK);
                    start=-1;
                }
            }
        }
    }
    ID hovering=0;
    uint64_t due=0;
    std::future<Reading> pending;
    std::string ocrStatus;
    void resetHover(){
        hovering=0;
        if(pending.valid())pending.wait();
        pending={};
    }
    void fallback(Card& c,float k,uint64_t now){
        if(hovering!=c.id){
            resetHover();hovering=c.id;due=now+400;
            attempts=0;preview={};
            ocrStatus="Waiting for tooltip";
        }
        if(pending.valid()){
            if(pending.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
            auto result=pending.get();
            ocrStatus=result.message;
            c.item=result.item;
            due=now+400;
        }else if(now>=due && attempts<3){
            auto game=ctx()->Game.GetGameWindow();
            bool screen=++attempts>1;
            auto image=tooltipCrop(game,k,c.y,screen,dx,dy);
            if(screen && image.data.empty()){
                screen=false;
                image=tooltipCrop(game,k,c.y,false,dx,dy);
            }
            captureSource=screen?"Foreground screen region":"Game window region";
            preview=image;
            due=now+400;
            if(image.data.empty()){ocrStatus="Tooltip region unavailable";return;}
            try{
                pending=std::async(std::launch::async,recognize,std::move(image));
                ocrStatus="Reading tooltip";
            }catch(...){ocrStatus="Cannot start Windows OCR";}
        }
    }
    std::string lastHover="No hover recorded";
    char manual[128]{};
    bool dirty=false,open=false;
    unsigned probe=0;
    uint64_t next=0,revision=0,expires=0,area=0,nextFallback=0;
    std::vector<Card> current;
    std::vector<Result> results;
    std::map<std::string,Result> quotes;
    std::string status="Waiting for Temple Console";
    const char* GetName()const override{return "Temple Helper";}
    bool WantsOverlay()const override{return true;}
    void OnEnable(bool)override{
        if(!DirectoryPath().empty()){
            std::ifstream in(DirectoryPath()/"weights.ini");
            rules.read(in);
            std::ifstream prefs(DirectoryPath()/"ocr.ini");
            prefs>>useOcr>>dx>>dy;
            dx=std::clamp(dx,-125,300);dy=std::clamp(dy,-200,200);
        }
        next=0;
    }
    void SaveSettings()override{
        if(!dirty || DirectoryPath().empty())return;
        std::ofstream out(DirectoryPath()/"weights.ini");
        rules.save(out);out.close();
        std::ofstream pref(DirectoryPath()/"ocr.ini");
        pref<<useOcr<<' '<<dx<<' '<<dy;pref.close();dirty=!out || !pref;
    }
    void clear(){
        resetHover();preview={};open=false;current.clear();results.clear();quotes.clear();
    }
    void OnDisable()override{clear();SaveSettings();}
    bool console(){
        auto& ui=ctx()->Ui;
        if(!ui.HasFindElements())return false;
        constexpr const char* titles[]={"Temple Console","Room Cards","TEMPLE CONSOLE","ROOM CARDS"};
        if(!ui.FindElements(0,titles[probe],UiMatchKind::StringId,14,true,1).empty())return true;
        probe=(probe+1)%4;
        return false;
    }
    std::vector<Text> read(float k, bool& heading){
        auto& ui=ctx()->Ui;
        std::vector<ID> tree;
        std::unordered_set<ID> seen;
        auto add=[&](ID id){
            if(id && tree.size()<3500 && seen.insert(id).second && ui.IsVisible(id))tree.push_back(id);
        };
        add(ui.GetGameUiRoot());add(ui.GetUiRoot());
        for(size_t i=0;i<tree.size() && tree.size()<3500;i++)
            for(auto child:ui.GetChildren(tree[i]))add(child);
        std::vector<Text> out;
        unplaced.clear();
        bool ambiguous=false;
        auto rects=ui.ComputeScreenRects(tree);
        for(size_t i=0;i<rects.size();++i){
            auto& r=rects[i];
            if(!r.ok || r.w<=0 || r.h<=0 || r.h>480*k || r.y<0 || r.y>1440*k ||
               (r.x>1350*k && r.y>100*k)){
                if(open || heading){
                    auto inspect=[&](std::string value){
                        if(value.empty() || lower(value).find("unique")==std::string::npos)return;
                        auto name=reward(clean(value));
                        if(name.empty() || name==":")return;
                        if(!unplaced.empty() && name!=unplaced)ambiguous=true;
                        unplaced=name;
                    };
                    inspect(ui.GetText(tree[i]));
                    inspect(ui.GetStringId(tree[i]));
                }
                continue;
            }
            auto value=clean(ui.GetText(tree[i]));
            if(value.empty() || (r.x>=335*k && r.y>100*k)){
                auto alternate=clean(ui.GetStringId(tree[i]));
                if(value.empty() || (!alternate.empty() && !reward(alternate).empty() && reward(value).empty()))
                    value=alternate;
            }
            if(value.empty())continue;
            auto key=lower(value);
            if((key=="temple console" && r.y<100*k) || (key=="room cards" && r.x<340*k))heading=true;
            out.push_back({tree[i],r.x/k,r.y/k,r.w/k,r.h/k,value});
        }
        if(ambiguous)unplaced.clear();
        return out;
    }
    // Some tooltip leaves have no usable rectangle. Only trust a single
    // explicit unique reward when there is just one possible vault.
    std::string unplaced;
    void scan(uint64_t now,float k,float x,float y){
        bool heading=console();
        if(!heading && !open && now<nextFallback){
            clear();status="Waiting for Temple Console";next=now+250;return;
        }
        if(!heading)nextFallback=now+2000;
        auto nodes=read(k,heading);
        if(!heading){clear();status="Waiting for Temple Console";next=now+300;return;}
        open=true;
        next=now+150;
        current=cards(nodes,rules,x,y,current);
        status=current.empty()?"Console detected, no card labels found":std::to_string(current.size())+" cards detected";
        bool reading=false;
        if(!ctx()->Game.IsMenuVisible()){
            for(auto& c:current)if(x>=0 && x<=510 && std::abs(c.y-y)<=65 && c.unique()){
                if(c.item.empty() && !unplaced.empty() &&
                   std::count_if(current.begin(),current.end(),[](auto& row){return row.unique();})==1)
                    c.item=unplaced;
                if(c.item.empty() && useOcr){
                    reading=true;fallback(c,k,now);
                }
                int nearby=0,lines=0;
                for(auto& n:nodes)if(n.x>=335 && std::abs(n.y-c.y)<=260){
                    ++nearby;
                    if(!reward(n.value).empty())++lines;
                }
                lastHover=c.name+" | Nearby labels "+std::to_string(nearby)+" | Reward lines "+
                    std::to_string(lines)+" | "+(c.item.empty()?"No item matched":c.item);
            }
        }
        if(!reading && hovering)resetHover();
        auto rev=ctx()->Prices.GetRevision();
        if(rev!=revision || now>=expires){quotes.clear();revision=rev;expires=now+5000;}
        results.clear();
        for(auto& c:current){
            if(c.item.empty())results.push_back(evaluate(c,rules,ctx()->Prices));
            else{
                auto [it,inserted]=quotes.try_emplace(c.item);
                if(inserted)it->second=evaluate(c,rules,ctx()->Prices);
                results.push_back(it->second);
            }
        }
    }
    static std::string format(const Result& r){
        if(r.weight<0)return r.caption;
        return r.caption+(r.caption.ends_with(" div")?"   |   ":" ")+std::to_string(r.weight)+"/1000";
    }
    void DrawUI()override{
        if(!HostCompatible() || !ctx()->ImGuiContext)return;
        auto& g=ctx()->Game;
        if(!g.IsInGame() || !g.IsForeground()){clear();next=0;return;}
        ImGui::SetCurrentContext(static_cast<ImGuiContext*>(ctx()->ImGuiContext));
        auto screen=g.GetScreenSize();
        if(screen.Height<=0 || screen.Width<=0)return;
        float k=screen.Height/1440.f;
        auto now=GetTickCount64();
        auto zone=g.GetAreaChangeCounter();
        if(zone!=area){area=zone;clear();next=0;}
        if(now>=next){
            POINT p{};
            HWND game=g.GetGameWindow();
            bool valid=game && GetCursorPos(&p) && ScreenToClient(game,&p);
            scan(now,k,valid?p.x/k:-1.f,valid?p.y/k:-1.f);
        }
        if(!open || g.IsMenuVisible())return;
        auto dl=ImGui::GetBackgroundDrawList();
        auto origin=ImGui::GetMainViewport()->Pos;
        for(size_t i=0;i<results.size();++i){
            auto& r=results[i];
            auto label=format(r);
            if(current[i].id==hovering && current[i].item.empty())
                label=attempts>=3 && !pending.valid()?"OCR stopped - see settings":pending.valid() || ocrStatus=="Waiting for tooltip"?"Reading tooltip...":"Retrying tooltip...";
            float size=std::max(11.f,18*k);
            auto font=ImGui::GetFont();
            auto dim=font->CalcTextSizeA(size,10000,0,label.c_str());
            if(dim.x>255*k){size*=255*k/dim.x;dim=font->CalcTextSizeA(size,10000,0,label.c_str());}
            float x=origin.x+270*k-dim.x,y=origin.y+(current[i].bottom+5+rules.offset)*k;
            auto color=r.weight<0?IM_COL32(180,185,196,255):r.weight>=750?IM_COL32(115,236,166,255):IM_COL32(252,211,129,255);
            dl->AddRectFilled({x-6*k,y-2*k},{x+dim.x+6*k,y+dim.y+2*k},IM_COL32(10,9,13,225),3*k);
            dl->AddText(font,size,{x,y},color,label.c_str());
        }
    }
    void DrawSettings()override{
        if(!ctx()->ImGuiContext)return;
        ImGui::SetCurrentContext(static_cast<ImGuiContext*>(ctx()->ImGuiContext));
        ImGui::TextUnformatted("Temple Helper   /   Room Cards");
        ImGui::TextWrapped("Hover a room to reveal its named reward. Market weights use 100 points per Divine, up to 1000.");
        dirty|=ImGui::SliderInt("Vertical offset",&rules.offset,-25,40,"%d px",ImGuiSliderFlags_AlwaysClamp);
        ImGui::Text("Last scan   %s",status.c_str());
        for(size_t i=0;i<results.size();++i)
            ImGui::Text("%s   %s   %s",current[i].name.c_str(),current[i].item.c_str(),format(results[i]).c_str());
        dirty|=ImGui::Checkbox("Read vault tooltip with Windows OCR",&useOcr);
        ImGui::TextWrapped("If the game supplies no reward text, hold the pointer over the vault for a second. Only the tooltip region is read locally. No image is saved or sent.");
        if(useOcr){
            ImGui::TextWrapped("After a miss, retries use the same area on the foreground screen. Move off and back to retry after three attempts.");
            dirty|=ImGui::SliderInt("Tooltip X adjustment",&dx,-125,300,"%d px",ImGuiSliderFlags_AlwaysClamp);
            dirty|=ImGui::SliderInt("Tooltip Y adjustment",&dy,-200,200,"%d px",ImGuiSliderFlags_AlwaysClamp);
            if(!ocrStatus.empty())ImGui::TextWrapped("%s",ocrStatus.c_str());
            drawPreview();
        }else preview={};
        ImGui::TextWrapped("Last vault hover   %s",lastHover.c_str());
        if(ImGui::InputText("Manual price check",manual,sizeof(manual)))quotes.clear();
        if(auto name=clean(manual);!name.empty()){
            auto [it,added]=quotes.try_emplace(name);
            if(added)it->second=evaluate({0,0,0,"",name},rules,ctx()->Prices);
            ImGui::TextUnformatted(format(it->second).c_str());
        }
        if(ImGui::CollapsingHeader("Room weights without a named reward")){
            ImGui::TextWrapped("These are personal priorities. They do not predict sale value or account for placement.");
            if(ImGui::Button("Reset weights")){rules.weights=Rules{}.weights;dirty=true;}
            for(auto& [key,v]:rules.weights)
                dirty|=ImGui::SliderInt(key.c_str(),&v,0,1000,"%d",ImGuiSliderFlags_AlwaysClamp);
        }
        if(dirty && !ImGui::IsAnyItemActive())SaveSettings();
    }
};
}
extern "C" PLUGIN_API Plugin* CreatePlugin(){return new Helper;}
extern "C" PLUGIN_API void DestroyPlugin(Plugin* p){delete p;}
POEFIXER_PLUGIN_INFO("poe_templeHelper","Temple Helper","0.1.3","Tenneteu","Show room weights and named reward prices on Temple Console cards.")
