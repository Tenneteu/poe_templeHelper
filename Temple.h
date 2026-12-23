#pragma once
#include "plugin_sdk/PluginSDK.h"
#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <map>
#include <unordered_set>
#include <string>
#include <vector>

namespace temple {
using namespace PluginSDK;
using ID=uintptr_t;
struct Text { ID id; float x,y,w,h; std::string value; };
inline std::string clean(std::string s){
    std::string out;
    for(size_t i=0;i<s.size();++i){
        unsigned char c=s[i];
        if(c==0xe2 && s.compare(i,3,"\xe2\x80\x99")==0){out+='\'';i+=2;continue;}
        if(std::isspace(c)){if(!out.empty() && out.back()!=' ')out+=' ';}
        else out+=char(c);
    }
    if(!out.empty() && out.back()==' ')out.pop_back();
    return out;
}
inline std::string lower(std::string s){
    for(auto& c:s)c=char(std::tolower((unsigned char)c));
    return s;
}
inline int score(double div){
    if(!std::isfinite(div) || div<=0)return 0;
    return div>=10 ? 1000 : std::min(999,int(std::round(div*100)));
}
inline double divine(const PriceResult& p,PriceRates rates){
    if(!p.found)return -1;
    if(p.divine>0 && std::isfinite(p.divine))return p.divine;
    double chaos=p.chaos>0?p.chaos:double(p.exalt)*rates.exaltedInChaos;
    if(chaos>0 && std::isfinite(chaos) && rates.divineInChaos>0 && std::isfinite(rates.divineInChaos))
        return chaos/rates.divineInChaos;
    return -1;
}
struct Rules {
    int offset=0;
    std::map<std::string,int> weights{
        {"Kishara's Vault",450},{"Tablet Research Vault",350},{"Vault of Reverence",600},
        {"Jiquani's Vault",300},{"Royal Access Chamber",850},{"Extraction Chamber",550},
        {"Sacrifice Room",400},{"Path",150},{"Guardhouse",300},{"Commander's Chamber",450},
        {"Depot",300},{"Bronzeworks",400},{"Dynamo",550},{"Spymaster's Study",800},
        {"Prosthetic Research",450},{"Surgeon's Ward",500},{"Chamber of Souls",500},
        {"Thaumaturge's Laboratory",650},{"Crimson Hall",700},{"Sealed Vault",550},
        {"Altar of Sacrifice",650},{"Golem Works",400},{"Garrison",300},{"Armoury",350},
        {"Corruption Chamber",700},{"Sacrificial Chamber",650},{"Treasure Vault",550},
        {"Spymaster",800},{"Generator",550},{"Thaumaturge",650},{"Other rooms",250}
    };
    void save(std::ostream& out)const{
        out<<offset<<'\n';
        for(auto& [name,v]:weights)out<<std::quoted(name)<<' '<<v<<'\n';
    }
    void read(std::istream& in){
        int n;std::string name;
        if(in>>n)offset=std::clamp(n,-25,40);
        while(in>>std::quoted(name)>>n)if(weights.contains(name))weights[name]=std::clamp(n,0,1000);
    }
};
struct Card {
    ID id; float y,bottom; std::string name,item;
    bool unique() const{return lower(name)=="ancient reliquary vault";}
};
struct Result {
    std::string caption;int weight=-1;
};
inline Result evaluate(const Card& c,const Rules& rules,const PricesService& prices){
    if(!c.item.empty()){
        auto price=prices.LookupPrice(c.item);
        auto div=divine(price,prices.GetRates());
        if(div<0)return {"Price unavailable"};
        char label[80];
        if(div<.001)snprintf(label,sizeof(label),"<0.001 div");
        else snprintf(label,sizeof(label),div<.1?"%.3f div":"%.2f div",div);
        return {label,score(div)};
    }
    if(c.unique())return {"Hover for price"};
    auto key=lower(c.name);
    for(auto& [name,v]:rules.weights)if(lower(name)==key)return {"Weight",v};
    return {"Est. weight",rules.weights.at("Other rooms")};
}
inline std::string reward(std::string line){
    auto key=lower(line);
    if(!key.starts_with("contains "))return {};
    auto sep=key.find(':');
    if(sep==std::string::npos)return {};
    auto prefix=key.substr(0,sep);
    if(prefix!="contains unique item" && prefix!="contains a unique item" &&
       prefix!="contains item" && prefix!="contains currency" && prefix!="contains rune" &&
       prefix!="contains lineage support gem" && prefix!="contains a lineage support gem")return {};
    auto item=clean(line.substr(sep+1));
    auto end=lower(item).find("room destabil");
    if(end!=std::string::npos)item=clean(item.substr(0,end));
    if(item.empty())return ":";
    return item.size()<=100?item:"";
}
inline bool isRoom(const std::string& value,const Rules& rules){
    auto name=lower(value);
    if(name.empty() || name.size()>60)return false;
    for(auto& [key,v]:rules.weights)if(lower(key)==name)return true;
    for(auto suffix:{" vault"," chamber"," barracks"," ward"," sanctum"," laboratory"," hall"," study"," works"," quarters"," room"})
        if(name.ends_with(suffix))return true;
    return name.starts_with("terraforming research");
}
// Positions in 1440-high reference units relative to the left edge.
inline std::vector<Card> cards(const std::vector<Text>& nodes,const Rules& rules,float mouseX,float mouseY,
                               const std::vector<Card>& previous){
    std::vector<Card> out;
    for(auto& n:nodes){
        if(n.x< -15 || n.x+n.w>335 || n.y<70 || n.y>1360 || n.h>105 || !isRoom(n.value,rules))continue;
        float mid=n.y+n.h/2;
        if(std::any_of(out.begin(),out.end(),[&](auto& c){return std::abs(c.y-mid)<48;}))continue;
        out.push_back({n.id,mid,n.y+n.h,n.value,{}});
    }
    std::sort(out.begin(),out.end(),[](auto& a,auto& b){return a.y<b.y;});
    bool same=out.size()==previous.size();
    for(size_t i=0;same && i<out.size();++i)
        same=out[i].id==previous[i].id && out[i].name==previous[i].name && std::abs(out[i].y-previous[i].y)<4;
    for(size_t i=0;i<out.size();++i){
        auto& c=out[i];
        if(same)c.item=previous[i].item;
        if(mouseX<0 || mouseX>480 || std::abs(mouseY-c.y)>64)continue;
        // Match tooltip heading and hovered row before accepting a reward.
        for(auto& title:nodes){
            if(title.x<440 || title.x>850 || lower(title.value)!=lower(c.name) || std::abs(title.y-c.y)>190)continue;
            for(auto& n:nodes){
                if(n.x<440 || n.x>1160 || n.y<title.y || n.y>title.y+235)continue;
                auto item=reward(n.value);
                if(item==":"){
                    item.clear();
                    float gap=1e6f;
                    for(auto& part:nodes){
                        float dx=part.x-n.x-n.w;
                        if(dx>=-8 && dx<60 && dx<gap && std::abs(part.y-n.y)<12 && part.id!=n.id &&
                           !part.value.empty() && part.value.size()<100){item=part.value;gap=dx;}
                    }
                }
                if(!item.empty()){c.item=item;break;}
            }
        }
    }
    return out;
}
}
