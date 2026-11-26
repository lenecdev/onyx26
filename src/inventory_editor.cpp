#include "menu_ui.hpp"
#include "modules/inventory_manager.hpp"
#include "ui/preferences.hpp"
#include <cctype>

namespace onyx {
namespace {
struct InventoryDrag {int choice,from;};
std::string lower(std::string s) {for(char& c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return s;}
void tile_label(const ui::Painter& p,ui::Rect box,std::string text,float alpha) {
    if(p.measure(text.c_str(),10)>box.width()) {
        do {
            if(text.empty())break;
            size_t last=text.size()-1;
            while(last>0 && (static_cast<unsigned char>(text[last])&0xc0)==0x80)--last;
            text.resize(last);
        } while(p.measure((text+"…").c_str(),10)>box.width());
        text+="…";
    }
    p.centered_label(box,text.c_str(),alpha,10);
}
}
bool MenuUi::inventory_visible(ModuleManager& modules) const {
    auto* module=dynamic_cast<InventoryManagerModule*>(modules.find("inventorymanager"));
    return module && (module->editor_open || inventory_editor.reveal.value>0);
}
void MenuUi::draw_inventory(ModuleManager& modules,bool visible,bool interactive,float delta,const ui::Painter& base) {
    auto* m=dynamic_cast<InventoryManagerModule*>(modules.find("inventorymanager"));
    if(!m)return;
    auto& state=inventory_editor;
    if(!visible)m->editor_open=false;
    const auto prefs=ui::preferences(modules);
    float reveal=state.reveal.update(m->editor_open?1.f:0.f,delta,prefs.reduced?48:24);
    m->icon_requests.clear();
    if(reveal<=0)return;
    const auto size=ImGui::GetIO().DisplaySize;


    if(size.x<540 || size.y<340){m->editor_open=false;return;}
    const float width=std::min(1200.f,size.x-24),height=std::min(700.f,size.y-32);
    const float left=(size.x-width)*.5f,top=(size.y-height)*.5f+(1-reveal)*14;
    ui::Rect panel{{left,top},{left+width,top+height}};
    ImGui::SetNextWindowPos({0,0});ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);
    ImGui::Begin("##inventory-editor",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoBackground|
        ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoScrollWithMouse|
        ((!visible || !interactive || !m->editor_open)?ImGuiWindowFlags_NoInputs:0));
    ui::Painter p{ImGui::GetWindowDrawList(),base.alpha*reveal,base.heading,base.accent,base.glass,base.glass.valid()?base.surface_opacity:ui::layout::panel_solid};
    if(inventory_capture && inventory_blur) {
        p.draw->AddCallback(inventory_capture,inventory_capture_data);
        p.draw->AddCallback(ImDrawCallback_ResetRenderState,nullptr);
        p.draw->AddImage(inventory_blur,{0,0},size,{0,base.glass.flip_y?1.f:0.f},{1,base.glass.flip_y?0.f:1.f},p.color(1,1,1));
        p.glass={inventory_blur,size,base.glass.flip_y};
        p.surface_opacity=base.surface_opacity;
    }
    p.draw->AddRectFilled({0,0},size,p.color(0,0,0,.30f));
    p.surface(panel);if(prefs.borders)p.draw->AddRect(panel.min,panel.max,p.white(.085f),ui::layout::panel_radius);
    ImGui::BeginDisabled(!m->editor_open || !interactive || reveal<.95f);
    if(ImGui::IsKeyPressed(ImGuiKey_Escape,false))m->editor_open=false;
    if(ImGui::IsMouseClicked(0) && !ImRect(panel.min,panel.max).Contains(ImGui::GetIO().MousePos))m->editor_open=false;
    p.text({left+16,top+8},"InventoryManager",.95f,14);
    const ui::Rect close{{panel.max.x-36,top+3},{panel.max.x-8,top+29}};
    if(ui::hit("close",close))m->editor_open=false;
    if(ImGui::IsItemHovered())p.draw->AddRectFilled(close.min,close.max,p.white(.07f),7);
    p.draw->AddLine({close.min.x+9,close.min.y+8},{close.max.x-9,close.max.y-8},p.white(.65f),1.5f);
    p.draw->AddLine({close.max.x-9,close.min.y+8},{close.min.x+9,close.max.y-8},p.white(.65f),1.5f);p.focus(close);


    const float tab_left=left+20,tab_top=top+38,tab_bottom=top+73,tab_span=112;
    p.draw->AddLine({tab_left,tab_bottom},{panel.max.x-20,tab_bottom},p.white(.075f));
    for(int tab=0;tab<2;++tab) {
        ui::Rect button{{tab_left+tab*tab_span,tab_top},{tab_left+(tab+1)*tab_span,tab_bottom}};
        if(ui::hit(tab?"whitelist-tab":"hotbar-tab",button) && state.tab!=tab) {
            state.tab_direction=tab>state.tab?1:-1;state.tab=tab;
            state.drag_choice=state.drag_from=state.drop_slot=-1;state.dragging=false;
        }
        state.tab_hover[tab].update(ImGui::IsItemHovered()?1.f:0.f,delta,26);
        p.focus(button);
    }
    if(prefs.reduced)state.tab_position={static_cast<float>(state.tab),0};
    else state.tab_position.update(static_cast<float>(state.tab),delta,28);
    const float indicator=std::clamp(state.tab_position.value,0.f,1.f);
    const float indicator_x=tab_left+indicator*tab_span;
    p.draw->AddRectFilled({indicator_x+14,tab_bottom-1},{indicator_x+tab_span-14,tab_bottom+1},p.accent_color(.95f),1);
    for(int tab=0;tab<2;++tab) {
        ui::Rect label{{tab_left+tab*tab_span,tab_top},{tab_left+(tab+1)*tab_span,tab_bottom}};
        const float selected=tab?indicator:1-indicator;
        p.centered_label(label,tab?"Whitelist":"Hotbar",.48f+selected*.47f+state.tab_hover[tab].value*(1-selected)*.15f,18);
    }
    if(prefs.reduced)state.tab_content={state.page==state.tab?1.f:0.f,0};
    else state.tab_content.update(state.page==state.tab?1.f:0.f,delta,state.page==state.tab?32:55);
    if(state.page!=state.tab && state.tab_content.value<.09f) {
        state.page=state.tab;state.tab_content={prefs.reduced?1.f:0.f,0};
        state.scroll_target=0;state.scroll={};state.settings_target=0;state.settings_scroll={};
    }
    const float content_alpha=std::clamp(state.tab_content.value,0.f,1.f);
    const float content_top=top+36+(prefs.reduced?0.f:(1-content_alpha)*8*state.tab_direction*(state.page==state.tab?1:-1));


    ImGui::BeginDisabled(state.page!=state.tab || content_alpha<.95f);
    ImGui::PushClipRect({left+1,tab_bottom+2},{panel.max.x-1,panel.max.y-1},true);
    p.alpha*=content_alpha;
    const float split=left+width*.62f;
    p.draw->AddLine({split,content_top+46},{split,panel.max.y-16},p.white(.065f));
    const float x=left+20,right=split-20;
    p.text({x,content_top+52},state.page?"Allowed items":"Hotbar",.95f,16);
    const float gap=5,cell=(right-x-gap*8)/9;
    const float hotbar_top=content_top+88,hotbar_bottom=hotbar_top+cell;
    std::array<ui::Rect,9> hotbar_icons{};
    bool accepted=false;
    auto icon=[&](int choice,ui::Rect r,const ui::Painter& painter) {
        const int entry=m->icon_item(choice);
        if(entry<0) {
            const ImVec2 mid{(r.min.x+r.max.x)*.5f,(r.min.y+r.max.y)*.5f};
            if(choice==0) {
                painter.draw->AddRect({mid.x-7,mid.y-4},{mid.x+7,mid.y+8},painter.white(.5f),3,0,1.5f);
                painter.draw->AddBezierCubic({mid.x-5,mid.y-4},{mid.x-5,mid.y-13},{mid.x+5,mid.y-13},{mid.x+5,mid.y-4},painter.white(.5f),1.5f);
            } else if(choice==1)painter.draw->AddLine({mid.x-7,mid.y},{mid.x+7,mid.y},painter.white(.45f),2);
            return;
        }
        if(std::find(m->icon_requests.begin(),m->icon_requests.end(),entry)==m->icon_requests.end())m->icon_requests.push_back(entry);
        const auto& art=m->catalogue[entry].art;
        const auto texture=art.atlas>=0 && art.atlas<2?inventory_atlases[art.atlas]:ImTextureID{};
        if(art.valid && texture) {
            painter.draw->AddImage(texture,r.min,r.max,{art.u0,art.v0},{art.u1,art.v1},painter.white());
        } else {

            painter.draw->AddRectFilled({r.min.x+4,r.min.y+4},{r.max.x-4,r.max.y-4},painter.white(.08f),5);
        }
    };
    auto drag=[&](int choice,int from,ui::Rect artwork) {
        if(ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoDisableHover|ImGuiDragDropFlags_SourceNoPreviewTooltip)) {
            InventoryDrag payload{choice,from};
            ImGui::SetDragDropPayload("ONYX_INVENTORY",&payload,sizeof(payload),ImGuiCond_Once);
            if(!state.dragging && !accepted) {
                state.drag_choice=choice;state.drag_from=from;state.drop_slot=-1;state.dragging=true;
                state.drag_origin={(artwork.min.x+artwork.max.x)*.5f,(artwork.min.y+artwork.max.y)*.5f};
                state.drag_x={state.drag_origin.x,0};state.drag_y={state.drag_origin.y,0};
                state.drag_size={artwork.width(),0};state.drag_alpha={0,0};
            }
            ImGui::EndDragDropSource();
        }
    };
    if(state.page==0) {
    for(int h=0;h<9;++h) {
        ImGui::PushID(h);const float sx=x+h*(cell+gap);
        ui::Rect slot{{sx,hotbar_top},{sx+cell,hotbar_bottom}};
        const float natural_side=std::min(30.f,cell-12);
        const float natural_top=hotbar_top+(cell-natural_side-(cell>=42?12:0))*.5f;
        hotbar_icons[h]={{sx+(cell-natural_side)*.5f,natural_top},{sx+(cell+natural_side)*.5f,natural_top+natural_side}};
        if(ui::hit("slot",slot))state.selected=h;
        bool hovered=ImGui::IsItemHovered();drag(m->choice(h),h,hotbar_icons[h]);
        if(ImGui::BeginDragDropTarget()) {
            hovered=true;
            if(const auto* payload=ImGui::AcceptDragDropPayload("ONYX_INVENTORY",ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
                const auto value=*static_cast<const InventoryDrag*>(payload->Data);
                if(value.from>=0 && value.from<9 && value.from!=h)m->assign(value.from,m->choice(h));
                m->assign(h,value.choice);state.selected=h;state.landing[h].value=1;
                state.drop_slot=h;state.dragging=false;accepted=true;
            }
            ImGui::EndDragDropTarget();
        }
        float hover=state.hover[h].update(hovered?1.f:0.f,delta);
        float landed=state.landing[h].update(0,delta,18);
        p.draw->AddRectFilled(slot.min,slot.max,state.selected==h?p.accent_color(.13f):p.white(.035f+hover*.055f),8);
        p.draw->AddRect(slot.min,slot.max,state.selected==h?p.accent_color(.7f):p.white(.09f+hover*.15f),8,0,1);
        const float side=std::min(30.f,cell-12)+landed*3;
        const float icon_top=hotbar_top+(cell-side-(cell>=42?12:0))*.5f-landed*3;
        ui::Painter item_painter=p;
        if(state.drag_choice==m->choice(h) && ((state.drag_from==h && (state.dragging || state.drop_slot<0)) || (!state.dragging && state.drop_slot==h)))
            item_painter.alpha*=1-state.drag_alpha.value;
        icon(m->choice(h),{{sx+(cell-side)*.5f,icon_top},{sx+(cell+side)*.5f,icon_top+side}},item_painter);
        if(cell>=42)tile_label(p,{{sx+4,hotbar_bottom-18},{sx+cell-4,hotbar_bottom-4}},m->label(m->choice(h)),.72f);
        p.focus(slot);ImGui::PopID();
    }
    p.label({x,hotbar_bottom+22},right,("Slot "+std::to_string(state.selected+1)+"  /  "+m->label(m->choice(state.selected))).c_str(),.7f,12);
    p.draw->AddLine({x,hotbar_bottom+52},{right,hotbar_bottom+52},p.white(.065f));
    p.text({x,hotbar_bottom+68},"Settings",.95f,14);
    const ui::Rect settings_area{{x,hotbar_bottom+93},{right,panel.max.y-18}};
    float settings_height=34;
    for(const auto& setting:m->settings)if(m->setting_visible(setting.id))settings_height+=setting_height(setting,m->id+"/"+setting.id)+3;
    if(ImRect(settings_area.min,settings_area.max).Contains(ImGui::GetIO().MousePos))state.settings_target-=ImGui::GetIO().MouseWheel*40;
    state.settings_target=std::clamp(state.settings_target,0.f,std::max(0.f,settings_height-settings_area.height()));
    float y=hotbar_bottom+97-state.settings_scroll.update(state.settings_target,delta,prefs.reduced?48:24);
    ImGui::PushClipRect(settings_area.min,settings_area.max,true);

    for(auto& setting:m->settings)if(m->setting_visible(setting.id)) {
        const std::string key=m->id+"/"+setting.id;
        const float height=setting_height(setting,key);
        draw_setting(*m,setting,key,{{x,y},{right,y+height}},p,delta);y+=height+3;
    }
    {
        const ui::Rect row{{x,y},{right,y+30}};
        if(ui::hit("bind",row)) {if(modules.binding()==m->id)modules.cancel_binding();else modules.begin_binding(*m);}
        bool listening=modules.binding()==m->id;if(listening)binding_drawn=true;
        p.text({x,y+7},"Bind",.7f,14);
        const auto label=listening?std::string("Press a key..."):m->bind.label();
        float w=std::max(58.f,p.measure(label.c_str())+16);
        p.draw->AddRectFilled({right-w,y+3},{right,y+27},p.white(listening?.16f:.055f),10);
        p.centered_label({{right-w,y+3},{right,y+27}},label.c_str(),.8f,14);p.focus(row);
    }
    ImGui::PopClipRect();
    } else {
        for(auto& setting:m->settings)if(setting.id=="discard_weaker")
            draw_setting(*m,setting,m->id+"/whitelist-gear",{{x,content_top+81},{right,content_top+113}},p,delta);
        const ui::Rect area{{x,content_top+125},{right,panel.max.y-18}};
        std::vector<int> selected;
        if(m->whitelisted(-2))selected.push_back(-2);
        for(int c=2;c<m->preset_count+static_cast<int>(m->catalogue.size());++c)if(m->whitelisted(c))selected.push_back(c);


        constexpr float inset=3;
        const float inner_width=area.width()-2*inset;
        const int cols=std::max(2,static_cast<int>((inner_width+8)/80));
        const float edge=(inner_width-8*(cols-1))/cols,step=edge+8;
        const int rows=static_cast<int>((selected.size()+cols-1)/cols);
        const float limit=std::max(0.f,2*inset+(rows?rows*step-8:0)-area.height());
        if(ImRect(area.min,area.max).Contains(ImGui::GetIO().MousePos))state.whitelist_target-=ImGui::GetIO().MouseWheel*step*2;
        state.whitelist_target=std::clamp(state.whitelist_target,0.f,limit);
        float offset=std::clamp(state.whitelist_scroll.update(state.whitelist_target,delta,prefs.reduced?48:24),0.f,limit);
        ImGui::PushClipRect(area.min,area.max,true);
        for(size_t i=0;i<selected.size();++i) {
            float xx=x+inset+(i%cols)*step,yy=area.min.y+inset+(i/cols)*step-offset;
            if(yy+edge<area.min.y || yy>area.max.y)continue;
            ui::Rect tile{{xx,yy},{xx+edge,yy+edge}};
            ImGui::PushID(selected[i]+5000);
            if(ui::hit("allowed",tile))m->toggle_whitelist(selected[i]);
            p.draw->AddRectFilled(tile.min,tile.max,p.accent_color(ImGui::IsItemHovered()?.19f:.10f),8);
            p.draw->AddRect(tile.min,tile.max,p.accent_color(.45f),8);
            float side=std::min(36.f,edge-20);
            icon(selected[i],{{xx+(edge-side)*.5f,yy+10},{xx+(edge+side)*.5f,yy+10+side}},p);
            tile_label(p,{{xx+4,yy+edge-20},{xx+edge-4,yy+edge-4}},m->label(selected[i]),.8f);
            p.focus(tile);ImGui::PopID();
        }
        if(selected.empty())p.text({x,area.min.y+12},"No allowed items",.45f,13);
        ImGui::PopClipRect();
    }
    const float rx=split+18,rend=panel.max.x-18;
    p.text({rx,content_top+52},"Item library",.95f,16);
    ImGui::SetCursorScreenPos({rx,content_top+79});ImGui::SetNextItemWidth(rend-rx);
    ImGui::PushStyleColor(ImGuiCol_FrameBg,p.white(.055f));ImGui::PushStyleColor(ImGuiCol_Text,p.white(.9f));
    ImGui::PushStyleColor(ImGuiCol_TextDisabled,p.white(.4f));ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{9,7});
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,7);
    if(ImGui::InputTextWithHint("##items","Search items or presets",state.search.data(),state.search.size()))state.scroll_target=0;
    ImGui::PopStyleVar(2);ImGui::PopStyleColor(3);
    const ui::Rect list{{rx,content_top+118},{rend,panel.max.y-18}};
    const int columns=std::max(2,static_cast<int>((rend-rx+5)/54));
    const float tile=(rend-rx-5*(columns-1))/columns,row=tile+5;
    const auto filter=lower(state.search.data());std::vector<int> presets,entries;
    for(int i=state.page?2:0;i<m->preset_count;++i)if(lower(m->label(i)).find(filter)!=std::string::npos)presets.push_back(i);
    if(state.page && lower("Armor").find(filter)!=std::string::npos)presets.insert(presets.begin(),-2);
    for(size_t i=0;i<m->catalogue.size();++i)if(lower(m->catalogue[i].name+" "+m->catalogue[i].key).find(filter)!=std::string::npos)entries.push_back(static_cast<int>(i)+m->preset_count);
    float total=52+row*((presets.size()+columns-1)/columns+(entries.size()+columns-1)/columns);
    float limit=std::max(0.f,total-list.height());
    if(ImRect(list.min,list.max).Contains(ImGui::GetIO().MousePos))state.scroll_target-=ImGui::GetIO().MouseWheel*row*2;
    state.scroll_target=std::clamp(state.scroll_target,0.f,limit);float scroll=state.scroll.update(state.scroll_target,delta,prefs.reduced?48:24);
    ImGui::PushClipRect(list.min,list.max,true);float ty=list.min.y-scroll;
    auto section=[&](const char* title,const std::vector<int>& choices) {
        p.text({rx,ty+4},title,.45f,11);ty+=26;
        for(size_t i=0;i<choices.size();++i) {
            const float yy=ty+(i/columns)*row,xx=rx+(i%columns)*(tile+5);
            if(yy+row<list.min.y || yy>list.max.y)continue;
            const int choice=choices[i];ImGui::PushID(choice+100);
            const ui::Rect tileRect{{xx,yy},{xx+tile,yy+row-5}};
            if(ui::hit("item",tileRect)) {
                if(state.page)m->toggle_whitelist(choice);
                else {m->assign(state.selected,choice);state.landing[state.selected].value=1;}
            }
            bool hovered=ImGui::IsItemHovered();
            const ui::Rect artwork{{xx+(tile-28)*.5f,yy+6},{xx+(tile+28)*.5f,yy+34}};
            if(!state.page)drag(choice,-1,artwork);
            bool selected=state.page?m->whitelisted(choice):m->choice(state.selected)==choice;
            p.draw->AddRectFilled(tileRect.min,tileRect.max,selected?p.accent_color(.14f):p.white(hovered?.085f:.025f),7);
            if(selected)p.draw->AddRect(tileRect.min,tileRect.max,p.accent_color(.45f),7);
            ui::Painter item_painter=p;
            if((state.dragging || state.drop_slot<0) && state.drag_from<0 && state.drag_choice==choice)item_painter.alpha*=1-state.drag_alpha.value;
            icon(choice,artwork,item_painter);
            tile_label(p,{{xx+4,yy+tile-18},{xx+tile-4,yy+tile-4}},m->label(choice),hovered?.95f:.65f);
            p.focus(tileRect);ImGui::PopID();
        }
        ty+=((choices.size()+columns-1)/columns)*row;
    };
    section("PRESETS",presets);section("ALL ITEMS",entries);
    if(presets.empty() && entries.empty())p.text({rx,ty+16},"No matching items",.45f,12);
    ImGui::PopClipRect();


    if(state.drag_choice>=0) {
        if(state.dragging && (!ImGui::IsMouseDown(0) || !m->editor_open || !ImGui::GetDragDropPayload())) {
            state.dragging=false;if(!accepted)state.drop_slot=-1;
        }
        ImVec2 target=state.dragging?ImGui::GetIO().MousePos:state.drag_origin;
        float side=state.drag_size.value;
        if(!state.dragging && state.drop_slot>=0) {
            const auto& to=hotbar_icons[state.drop_slot];
            target={(to.min.x+to.max.x)*.5f,(to.min.y+to.max.y)*.5f};
            side=state.drag_size.update(to.width(),delta,24);
        }
        if(prefs.reduced) {
            state.drag_x={target.x,0};state.drag_y={target.y,0};state.drag_alpha={state.dragging?1.f:0.f,0};
        } else {
            state.drag_x.update(target.x,delta,state.dragging?48:30);
            state.drag_y.update(target.y,delta,state.dragging?48:30);
            state.drag_alpha.update(state.dragging?1.f:0.f,delta,state.dragging?28:22);
        }
        if(state.drag_alpha.value>0) {
            ui::Painter flying{ImGui::GetForegroundDrawList(),p.alpha*state.drag_alpha.value,p.heading,p.accent};
            const ImVec2 center{state.drag_x.value,state.drag_y.value};
            icon(state.drag_choice,{{center.x-side*.5f,center.y-side*.5f},{center.x+side*.5f,center.y+side*.5f}},flying);
        } else if(!state.dragging) {state.drag_choice=state.drag_from=state.drop_slot=-1;}
    }
    ImGui::PopClipRect();ImGui::EndDisabled();
    ImGui::EndDisabled();ImGui::End();ImGui::PopStyleVar(2);
}
}
