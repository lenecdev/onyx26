#include "menu_ui.hpp"
#include "menu_fonts.hpp"
#include "modules/builtin_modules.hpp"
#include "modules/config.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <filesystem>
using namespace onyx;
static void preview_capture(const ImDrawList*,const ImDrawCmd*) {}
static void dump(const std::filesystem::path& dir) {
    std::filesystem::create_directories(dir);
    auto& io=ImGui::GetIO();unsigned char* pixels;int w,h;io.Fonts->GetTexDataAsRGBA32(&pixels,&w,&h);
    std::ofstream font(dir/"font.rgba",std::ios::binary);font.write(reinterpret_cast<char*>(pixels),w*h*4);
    std::ofstream vertices(dir/"vertices.bin",std::ios::binary),meta(dir/"draw.json");
    meta<<"{\"width\":"<<io.DisplaySize.x<<",\"height\":"<<io.DisplaySize.y<<",\"fontWidth\":"<<w<<",\"fontHeight\":"<<h<<",\"commands\":[";
    bool first=true;int offset=0;
    for(auto* list:ImGui::GetDrawData()->CmdLists)for(const auto& cmd:list->CmdBuffer) {
        if(cmd.UserCallback) {
            if(cmd.UserCallback==preview_capture){if(!first)meta<<',';first=false;meta<<"{\"capture\":true}";}
            continue;
        }
        if(!first)meta<<',';first=false;
        meta<<"{\"offset\":"<<offset<<",\"count\":"<<cmd.ElemCount<<",\"texture\":"<<cmd.GetTexID()<<",\"clip\":["<<cmd.ClipRect.x<<','<<cmd.ClipRect.y<<','<<cmd.ClipRect.z<<','<<cmd.ClipRect.w<<"]}";
        for(unsigned i=0;i<cmd.ElemCount;++i) {
            const auto& v=list->VtxBuffer[cmd.VtxOffset+list->IdxBuffer[cmd.IdxOffset+i]];
            float row[]{v.pos.x,v.pos.y,v.uv.x,v.uv.y,(v.col&255)/255.f,((v.col>>8)&255)/255.f,((v.col>>16)&255)/255.f,((v.col>>24)&255)/255.f};
            vertices.write(reinterpret_cast<char*>(row),sizeof(row));
        }
        offset+=cmd.ElemCount;
    }
    meta<<"]}";
}
int main(int argc,char** argv) {
    ImGui::CreateContext();auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.DisplaySize={1280,800};io.DeltaTime=1.f/60;
    MenuFonts fonts;fonts.init(io);unsigned char* pixels;int w,h;io.Fonts->GetTexDataAsRGBA32(&pixels,&w,&h);io.Fonts->SetTexID(1);
    auto modules=make_module_manager();modules.find("appearance")->setting<ColorSetting>("accent").set(0xB07CFF);MenuUi menu;
    auto* m=dynamic_cast<InventoryManagerModule*>(modules.find("inventorymanager"));assert(m);
    const char* keys[]{"diamond_sword","diamond_axe","diamond_pickaxe","shears","snowball","fishing_rod","golden_apple","oak_planks","bow","crossbow","trident","mace","diamond_shovel","diamond_hoe","ender_pearl","shield","cooked_beef","netherite_sword","netherite_pickaxe","diamond_spear","egg","acacia_boat","amethyst_shard","apple","arrow","baked_potato","beef","blaze_rod","bone","book","bread","diamond_chestplate"};
    for(int i=0;i<32;++i) {
        std::string label=keys[i];for(auto& c:label)if(c=='_')c=' ';label[0]=static_cast<char>(std::toupper(label[0]));
        m->catalogue.push_back({i+1,std::string("minecraft:")+keys[i],label,{(i%8)/8.f,(i/8)/4.f,(i%8+1)/8.f,(i/8+1)/4.f,0,true,false}});
    }
    if(argc>1){menu.inventory_blur=3;menu.inventory_capture=preview_capture;}
    menu.inventory_atlases={2,2};m->editor_open=true;m->set_enabled(true);

    ImGui::GetStyle().Colors[ImGuiCol_DragDropTarget]={1,.7f,.03f,1};
    const auto forbidden_outline=ImGui::GetColorU32(ImGuiCol_DragDropTarget);
    auto frame=[&] {
        ImGui::NewFrame();ImGui::PushFont(fonts.fonts[0]);menu.draw(modules,true,true,io.DeltaTime);ImGui::PopFont();ImGui::Render();
        for(auto* list:ImGui::GetDrawData()->CmdLists)for(const auto& v:list->VtxBuffer) {
            assert(std::isfinite(v.pos.x)&&std::isfinite(v.pos.y));assert(v.col!=forbidden_outline);
        }
        for(auto* window:GImGui->Windows)assert(!window->Active || !(window->Flags&ImGuiWindowFlags_Tooltip));
    };
    auto click=[&](float x,float y){io.AddMousePosEvent(x,y);frame();io.AddMouseButtonEvent(0,true);frame();io.AddMouseButtonEvent(0,false);frame();};
    for(int i=0;i<60;++i)frame();assert(m->editor_open && !m->icon_requests.empty());

    click(176,211);click(951,258);assert(m->choice(1)==2);

    io.AddMousePosEvent(1012,258);frame();io.AddMouseButtonEvent(0,true);frame();
    io.AddMousePosEvent(990,286);frame();
    const auto& ghost=ImGui::GetForegroundDrawList()->VtxBuffer;
    assert(ghost.Size==4 && std::abs(ghost[1].pos.x-ghost[0].pos.x-28)<.01f);
    io.AddMousePosEvent(254,211);frame();frame();
    io.AddMouseButtonEvent(0,false);frame();frame();assert(m->choice(2)==3);

    io.AddMousePosEvent(254,211);frame();io.AddMouseButtonEvent(0,true);frame();io.AddMousePosEvent(264,221);frame();
    io.AddMousePosEvent(176,211);frame();frame();io.AddMouseButtonEvent(0,false);frame();frame();
    assert(m->choice(1)==3 && m->choice(2)==2);
    for(int i=0;i<60;++i)frame();assert(ImGui::GetForegroundDrawList()->VtxBuffer.empty());

    io.AddMousePosEvent(176,211);frame();io.AddMouseButtonEvent(0,true);frame();
    io.AddMousePosEvent(186,221);frame();io.AddMousePosEvent(10,10);frame();
    io.AddMouseButtonEvent(0,false);frame();
    assert(m->choice(1)==3 && ImGui::GetForegroundDrawList()->VtxBuffer.Size==4);
    for(int i=0;i<60;++i)frame();assert(ImGui::GetForegroundDrawList()->VtxBuffer.empty());

    io.AddMousePosEvent(176,211);for(int i=0;i<90;++i)frame();
    m->assign(8,23);auto restored=make_module_manager();assert(apply_config(restored,serialize_config(modules)).empty());
    auto* copy=dynamic_cast<InventoryManagerModule*>(restored.find("inventorymanager"));copy->catalogue=m->catalogue;
    assert(copy->choice(8)==23 && copy->snapshot().exact[8]==2);
    auto indicator_x=[] {
        float x=1000;
        auto* window=ImGui::FindWindowByName("##inventory-editor");assert(window);
        for(const auto& v:window->DrawList->VtxBuffer)
            if(v.pos.y>=122 && v.pos.y<=124 && (v.col&0xffffff)==0xff7cb0 && (v.col>>24)>200)x=std::min(x,v.pos.x);
        assert(x<400);return x;
    };
    const float initial_indicator=indicator_x();
    click(228,105);
    assert(indicator_x()>initial_indicator+1 && indicator_x()<initial_indicator+111);

    const int unchanged=m->choice(0);const bool allowed_before=m->whitelisted(2);
    click(890,258);assert(m->choice(0)==unchanged && m->whitelisted(2)==allowed_before);

    click(116,105);click(228,105);
    for(int i=0;i<45;++i)frame();
    assert(std::abs(indicator_x()-initial_indicator-112)<1);

    assert(m->whitelisted(2));

    click(890,258);assert(!m->whitelisted(2));
    click(890,258);assert(m->whitelisted(2));
    m->toggle_whitelist(18);assert(m->whitelisted(18));
    auto saved=serialize_config(modules);auto whitelistCopy=make_module_manager();
    assert(apply_config(whitelistCopy,saved).empty());
    auto* savedModule=dynamic_cast<InventoryManagerModule*>(whitelistCopy.find("inventorymanager"));
    assert(savedModule->whitelisted(18));
    click(116,105);
    for(int i=0;i<45;++i)frame();
    io.AddKeyEvent(ImGuiKey_Escape,true);frame();io.AddKeyEvent(ImGuiKey_Escape,false);frame();assert(!m->editor_open);

    io.DisplaySize={640,400};m->editor_open=true;for(int i=0;i<60;++i)frame();
    io.DisplaySize={1280,800};for(int i=0;i<9;++i)m->assign(i,InventoryManagerSnapshot{}.slots[i]);
    io.AddMousePosEvent(0,0);for(int i=0;i<60;++i)frame();
    if(argc>2 && std::string(argv[2])=="whitelist") {
        m->setting<MultiSelectSetting>("whitelist").set_names({"preset:armor"});
        m->setting<MultiSelectSetting>("whitelist_excluded").set_names({});
        click(228,105);io.AddMousePosEvent(0,0);for(int i=0;i<60;++i)frame();
    }
    if(argc>1)dump(argv[1]);
    ImGui::DestroyContext();std::cout<<"PASS: inventory editor click, drag/drop, swapping, persistence, animated source-size drag/cancel, no tooltips/default outline, Escape and responsive layout\n";
}
