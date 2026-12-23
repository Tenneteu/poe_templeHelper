#include "poe_templeHelper.cpp"
#include <iostream>
#include <sstream>
#define CHECK(x) if(!(x)){std::cerr<<"Failed line "<<__LINE__<<" "<<#x<<"\n";return 1;}
int main(int argc,char** argv){
    if(argc==2){
        Pixels sample{662,238,std::vector<uint8_t>(662*238)};
        std::ifstream input(argv[1],std::ios::binary);
        CHECK(input.read(reinterpret_cast<char*>(sample.data.data()),sample.data.size()));
        auto result=std::async(std::launch::async,recognize,std::move(sample)).get();
        std::cout<<result.message<<std::endl;
        CHECK(result.item=="Demon Stitcher");
        return 0;
    }
    CHECK(parseLines({"Contains Unique Item:", "Demon Stitcher"}).item=="Demon Stitcher");
    CHECK(parseLines({"Ancient Reliquary Vault","Contains Unique ltem: Demon Stitcher"}).item=="Demon Stitcher");
    CHECK(parseLines({"Contains Unique Item:", "Room Destabilises once accessible"}).item.empty());
    CHECK(parseLines({"Unrelated words"}).item.empty());
    CHECK(recognize({12,12,std::vector<uint8_t>(144,255)}).message=="Blank tooltip region");
    Rules rules;
    CHECK(score(0)==0 && score(.5)==50 && score(2.35)==235 && score(9.999)==999 && score(10)==1000 && score(150)==1000);
    CHECK(divine({true,200,0,0},{100,1})==2 && divine({},{})<0);
    std::vector<Text> nodes{
        {1,88,395,182,30,"Kishara's Vault"},{2,9,540,261,27,"Tablet Research Vault"},
        {3,55,670,215,56,clean("Ancient Reliquary\nVault")},{4,88,828,182,30,"Kishara's Vault"},
        {5,9,970,261,27,"Tablet Research Vault"},{6,522,629,360,29,"Ancient Reliquary Vault"},
        {7,619,730,370,25,"Contains Unique Item: Demon Stitcher Room Destabilises once accessible"}
    };
    auto list=cards(nodes,rules,370,695,{});
    CHECK(list.size()==5 && list[2].item=="Demon Stitcher" && list[0].item.empty());
    CHECK(cards(nodes,rules,370,840,list)[2].item=="Demon Stitcher");
    CHECK(cards(nodes,rules,370,840,{})[2].item.empty());
    nodes[6].value="Contains Unique Item:";nodes[6].w=211;
    nodes.push_back({8,837,730,130,25,"Demon Stitcher"});
    nodes.push_back({9,40,1130,230,54,"Ancient Reliquary Vault"});
    auto split=cards(nodes,rules,370,696,list);
    CHECK(split.size()==6 && split[2].item=="Demon Stitcher" && split[5].item.empty());
    auto rich=nodes;
    rich.erase(rich.begin()+5,rich.begin()+8);
    rich.push_back({10,486,725,620,66,"Uniques Vault Contains Unique Item: <unique>{Demon Stitcher} Room Destabilises once accessible"});
    CHECK(cards(rich,rules,370,695,{})[2].item=="Demon Stitcher");
    CHECK(cards(rich,rules,-1,-1,{})[2].item=="Demon Stitcher");
    CHECK(cards(rich,rules,370,840,{})[2].item.empty());
    CHECK(reward("Contains Unique Item: [Unique|Demon Stitcher]")=="Demon Stitcher");
    nodes[2].id=20;
    nodes.erase(nodes.begin()+5,nodes.begin()+8);
    CHECK(cards(nodes,rules,-1,-1,split)[2].item.empty());
    HostAbi host{};host.size_bytes=sizeof(host);host.version=PLUGIN_SDK_VERSION;
    host.prices.lookup_price=[](const char* name,PriceResultAbi* out){
        if(std::string(name)!="Demon Stitcher")return 0;
        out->found=1;out->divine=3.25f;return 1;
    };
    PricesService prices;prices.Init(&host.prices,&host);
    CHECK(Helper::format(evaluate(list[2],rules,prices))=="3.25 div   |   325/1000");
    CHECK(evaluate(list[0],rules,prices).weight==450);
    CHECK(evaluate(split[5],rules,prices).weight<0);
    list[2].item="Unpriced";CHECK(evaluate(list[2],rules,prices).caption=="Price unavailable");
    rules.weights["Kishara's Vault"]=720;std::stringstream data;rules.save(data);Rules again;again.read(data);
    CHECK(evaluate(list[0],again,prices).weight==720);
    // Exercise the fallback for a host exposing text but no title search.
    static bool showing=true;
    host.ui.get_game_ui_root=[]()->uintptr_t{return 1;};
    host.ui.is_visible=[](uintptr_t id){return int(id==1 || showing);};
    host.ui.enumerate_children=[](uintptr_t id,PsdkUiChildVisitorFn cb,void* u){
        if(id==1)for(int i=2;i<=5;++i)cb(i,i-2,u);
    };
    host.ui.get_text=[](uintptr_t id,char* buf,size_t cap)->size_t{
        const char* text=id==2?"Temple Console":id==5?"Contains Unique Item: Demon Stitcher":"Ancient Reliquary Vault";
        if(buf && cap>strlen(text))strcpy_s(buf,cap,text);
        return strlen(text)+1;
    };
    static bool rectMissing=false;
    host.compute_screen_rects=[](const uintptr_t* ids,int count,PsdkScreenRectAbi* rect){
        for(int i=0;i<count;++i){
            auto id=ids[i];auto& r=rect[i];r.ok=id!=1 && !(rectMissing && id==5);r.w=210;r.h=26;
            r.x=id==2?1600:id==3?55:520;r.y=id==2?20:id==3?680:id==4?630:730;
        }
        return count;
    };
    Helper plugin;PluginSDK_AttachHost(&plugin,&host,".");
    plugin.scan(100,1,375,695);
    CHECK(plugin.open && plugin.results.size()==1 && plugin.results[0].weight==325);
    plugin.scan(300,1,-1,-1);
    CHECK(plugin.open && plugin.results[0].weight==325);
    plugin.clear();
    rectMissing=true;
    plugin.scan(2400,1,375,695);
    CHECK(plugin.open && plugin.results[0].weight==325);
    showing=false;plugin.scan(2500,1,-1,-1);
    CHECK(!plugin.open && plugin.current.empty() && plugin.results.empty());
    auto dll=LoadLibraryW(L"poe_templeHelper.dll");CHECK(dll && GetProcAddress(dll,"CreatePlugin"));
    FreeLibrary(dll);
    std::cout<<"PASS - five cards, duplicate rows, split tooltip, price lookup, cap, missing quotes, settings and DLL load\n";
}
