#include "accounts_ui.hpp"
#include "ui/account_icons.hpp"
#include <cstdio>
#include <cstring>

namespace onyx {
namespace {
enum class ButtonStyle { secondary, primary, quiet, danger };
using Icon = ui::AccountIcon;
constexpr float body_text = 16;
constexpr float caption_text = 14;
constexpr float panel_padding = 20;
constexpr float footer_y = 500-panel_padding-32;

struct AccountPainter : ui::Painter {
    float delta{};
    bool reduced{};
    bool interactive = true;
    ui::Sprite login{};


    bool hit(const char* id, ui::Rect rect) const {
        if (!interactive) ImGui::PushItemFlag(ImGuiItemFlags_Disabled,true);
        const bool pressed = ui::hit(id,rect);
        if (!interactive) ImGui::PopItemFlag();
        return pressed;
    }
    void icon(Icon shape, ImVec2 at, float size, ImU32 ink) const {
        if (shape == Icon::login && login.valid)
            pixel_image(login.id,at,{at.x+size,at.y+size},login.uv_min,login.uv_max,ink);
        else ui::account_icon(draw,shape,at,size,ink);
    }


    float motion(const char* name, float target, float initial = 0) const {
        auto* storage = ImGui::GetStateStorage();
        const auto id = ImGui::GetID(name);
        const auto velocity_id = ImHashStr("velocity",0,id);
        ui::Motion state{storage->GetFloat(id,initial),storage->GetFloat(velocity_id,0)};
        if (reduced) state = {target,0}; else state.update(target,delta,24);
        storage->SetFloat(id,state.value); storage->SetFloat(velocity_id,state.velocity);
        return state.value;
    }
};

void icon_label(const AccountPainter& p, ui::Rect rect, const char* text, float k,
                Icon icon, ImU32 ink, float font_size = body_text) {
    const float lead = icon == Icon::none ? 0.0f : 22*k;
    const float size = font_size*k;
    const float width = lead+p.measure(text,size);
    const float x = std::max(rect.min.x+6*k,rect.min.x+(rect.width()-width)*.5f);
    const float cy = (rect.min.y+rect.max.y)*.5f;
    p.draw->PushClipRect(rect.min,rect.max,true);
    if (icon != Icon::none) p.icon(icon,{x,cy-8*k},16*k,ink);
    p.tinted_text({x+lead,cy-size*.5f},text,ink,size);
    p.draw->PopClipRect();
}




void slide(ImDrawList* draw, int first_vertex, int first_command, float offset) {
    for (int i = first_vertex; i < draw->VtxBuffer.Size; ++i) draw->VtxBuffer[i].pos.y += offset;
    for (int i = first_command; i < draw->CmdBuffer.Size; ++i) {
        draw->CmdBuffer[i].ClipRect.y += offset;
        draw->CmdBuffer[i].ClipRect.w += offset;
    }
}

AccountPainter control_painter(const AccountPainter& p) {
    auto out = p;
    if (ImGui::GetCurrentContext()->CurrentItemFlags & ImGuiItemFlags_Disabled)
        out.alpha *= ImGui::GetStyle().DisabledAlpha;
    return out;
}

bool button(const AccountPainter& p, const char* id, const char* text, ui::Rect rect,
            float k, ButtonStyle style = ButtonStyle::secondary, Icon icon = Icon::none) {
    const bool pressed = p.hit(id, rect);
    if (!ImGui::IsItemVisible()) return pressed;
    const bool hovered = ImGui::IsItemHovered();
    const bool held = ImGui::IsItemActive() && ImGui::IsMouseDown(0);
    ImGui::PushID(id);
    const float glow = p.motion("hover",hovered ? 1.0f : 0.0f);
    const float down = p.motion("press",held ? 1.0f : 0.0f);
    ImGui::PopID();

    rect.min.x += down*k; rect.max.x -= down*k;
    rect.min.y += down*k; rect.max.y -= down*k;
    const auto ink = control_painter(p);
    const bool primary = style == ButtonStyle::primary;
    const bool danger = style == ButtonStyle::danger;
    const auto fill = primary ? ink.accent_color(.7f+.12f*glow-.08f*down)
        : danger ? ink.rgb(0xED7777,.025f+.07f*glow)
        : ink.white((style == ButtonStyle::quiet ? 0.0f : .055f)+.055f*glow);
    ink.draw->AddRectFilled(rect.min, rect.max, fill, 9*k);
    if (style != ButtonStyle::quiet && !danger)
        ink.draw->AddRect(rect.min, rect.max, ink.white(.055f+.045f*glow), 9*k);
    const ImU32 text_color = primary && ui::Painter::luminance(p.accent) > .45f
        ? ink.rgb(0x101412) : danger ? ink.rgb(0xF29A9A) : ink.white(.92f);
    icon_label(ink,rect,text,k,icon,text_color);
    ink.focus(rect);
    return pressed;
}

void input(const AccountPainter& p, const char* label, const char* hint, char* data,
           std::size_t capacity, ui::Rect r, float k, bool secret = false) {
    const auto ink = control_painter(p);
    ink.text(r.min, label, .72f, caption_text*k);
    ImGui::SetCursorScreenPos({r.min.x,r.min.y+20*k});
    ImGui::SetNextItemWidth(r.width());
    ImGui::PushID(label);
    ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha,1.0f);
    ImGui::BeginDisabled(!p.interactive);
    ImGui::InputTextWithHint("##value",hint,data,capacity,
        secret ? ImGuiInputTextFlags_Password : ImGuiInputTextFlags_None);
    ImGui::EndDisabled();
    ImGui::PopStyleVar();
    const ui::Rect field{ImGui::GetItemRectMin(),ImGui::GetItemRectMax()};
    ink.draw->AddRect(field.min,field.max,ImGui::IsItemActive() ? ink.accent_color(.65f) : ink.white(.10f),6*k);
    ink.focus(field);
    ImGui::PopID();
}

void toggle(const AccountPainter& p, const char* name, bool& value, ui::Rect r, float k) {
    const bool was_on = value;
    if (p.hit(name,r)) value = !value;
    ImGui::PushID(name);
    const float on = p.motion("switch",value ? 1.0f : 0.0f,was_on ? 1.0f : 0.0f);
    ImGui::PopID();
    const auto ink = control_painter(p);
    const float cy = (r.min.y+r.max.y)*.5f;
    ink.label({r.min.x,cy-body_text*k*.5f},r.max.x-46*k,name,.9f,body_text*k);
    const ui::Rect track{{r.max.x-32*k,cy-9*k},{r.max.x,cy+9*k}};
    ink.draw->AddRectFilled(track.min,track.max,ink.white(.16f),9*k);
    ink.draw->AddRectFilled(track.min,track.max,ink.accent_color(.8f*on),9*k);
    ink.draw->AddCircleFilled({track.min.x+(9+14*on)*k,cy},6*k,ink.white());
    ink.focus(r);
}


void spinner(const ui::Painter& p, ImVec2 center, float radius, float k, ImU32 color) {
    const float t = static_cast<float>(ImGui::GetTime());
    const float a = t*5.5f;
    p.draw->PathArcTo(center,radius,a,a+IM_PI*1.5f,20);
    p.draw->PathStroke(color,ImDrawFlags_None,std::max(1.6f*k,1.2f));
}
void status_message(const ui::Painter& p, ui::Rect r, const char* text, float k, bool error) {


    const auto fit = p.fitted(body_text*k);
    const float height = std::min(r.height(),fit.font->CalcTextSizeA(fit.size,FLT_MAX,r.width(),text).y);
    const ImVec2 at(r.min.x,r.min.y+(r.height()-height)*.5f);
    p.draw->PushClipRect(r.min,r.max,true);
    p.face_text(fit.font,fit.size,at,text,error ? p.rgb(0xF29A9A) : p.white(.8f),r.width());
    p.draw->PopClipRect();
}



bool trim_empty(const char* text) {
    for (; text && *text; ++text) if (*text!=' ' && *text!='\t' && *text!='\r' && *text!='\n') return false;
    return true;
}
const char* account_type(const accounts::Account& account) {
    return account.type == "offline" ? "Offline" : account.type == "microsoft" ? "Microsoft" : "Access token";
}

void avatar(const ui::Painter& p, const accounts::Account& account, ui::Rect r, float k) {
    p.draw->AddRectFilled(r.min,r.max,p.white(.065f),6*k);
    accounts::request_head(account.uuid);
    if (account.has_head) {
        const float pixel = r.width()/8;
        for (int y=0;y<8;++y) for (int x=0;x<8;++x) {
            const ImVec2 at(r.min.x+x*pixel,r.min.y+y*pixel);
            p.draw->AddRectFilled(at,{at.x+pixel,at.y+pixel},p.rgb(account.head[y*8+x]));
        }
    } else {
        p.centered_label(r,account.name.substr(0,1).c_str(),.85f,16*k);
    }
    p.draw->AddRect(r.min,r.max,p.white(.12f),2*k);
}
}
void AccountsUi::clear_input() {
    value.fill(0);
    if (ImGui::GetCurrentContext()) ImGui::ClearActiveID();
}
void AccountsUi::close() {
    if (!opened) return;
    accounts::submit({accounts::Action::cancel});


    opened = false; awaiting_add = false;
    if (ImGui::GetCurrentContext()) ImGui::ClearActiveID();
}
void AccountsUi::open_proxy() {
    opened = true; proxy_only = true; awaiting_add = false; clear_input();
    page = shown_page = Page::proxy; selected = shown_selected = -1;

    proxy_fields_pending = true;
}
void AccountsUi::reset() {
    close(); enter = {}; page_fade = {1,0}; store_buying = false;
    proxy_only = proxy_fields_pending = false;
    value.fill(0); password.fill(0); shown_view = {};
    page = shown_page = Page::list; selected = shown_selected = -1;
}
void AccountsUi::draw(bool interactive, float scale, float delta, const ui::Preferences& prefs, ui::Glass glass) {
    if (!visible()) return;
    const float target = opened ? 1.0f : 0.0f;
    if (prefs.reduced) enter = {target,0}; else enter.update(target,delta,18);
    const float progress = std::clamp(enter.value,0.0f,1.0f);
    if (!opened && progress < .001f) { reset(); return; }
    interactive = interactive && opened;
    if (opened) shown_view = accounts::view();
    const auto& view = shown_view;
    if (proxy_fields_pending && opened && view.ready) {
        proxy_fields_pending = false;
        proxy_enabled=view.proxy.enabled; protocol=view.proxy.protocol=="http" ? 1 : 0;
        std::snprintf(address.data(),address.size(),"%s",view.proxy.address.c_str());
        std::snprintf(username.data(),username.size(),"%s",view.proxy.username.c_str());
        std::snprintf(password.data(),password.size(),"%s",view.proxy.password.c_str());
    }
    if (awaiting_add && !view.busy) {
        awaiting_add = false;
        if (view.accounts.size() > before_add) { page = Page::list; clear_input(); }
    }


    if (store_buying && !view.busy) {
        store_buying = false;
        if (page == Page::store) { page = Page::list; store_tab = 0; clear_input(); }
    }
    if (interactive && ImGui::IsKeyPressed(ImGuiKey_Escape,false)) {
        if (proxy_only) close();
        else if (page != Page::list) {
            accounts::submit({accounts::Action::cancel}); page = Page::list;
            awaiting_add=false; clear_input(); password.fill(0);
        }
        else close();
        interactive = interactive && opened;
    }


    const bool changing = page != shown_page || selected != shown_selected;
    if (opened && prefs.reduced) {
        shown_page=page; shown_selected=selected; page_fade={1,0};
    } else if (opened) {
        page_fade.update(changing ? 0.0f : 1.0f,delta,30);
        if (changing && page_fade.value < .04f) {
            shown_page=page; shown_selected=selected;
            page_fade={.04f,0};
        }
    }
    const float content = std::clamp(page_fade.value,0.0f,1.0f);
    const auto display = ImGui::GetIO().DisplaySize;
    if (display.x <= 0 || display.y <= 0) return;



    const float k = std::min({scale,display.x*.9f/640,display.y*.9f/500});
    if (k <= 0) return;
    const float width = 640*k, height = 500*k;
    const float left = std::clamp((display.x-width)*.5f+offset.x,0.0f,display.x-width);
    const float top = std::clamp((display.y-height)*.5f+offset.y,0.0f,display.y-height);
    const float travel = prefs.reduced ? 0 : std::min((1-progress)*24*k,display.y-height-top);
    const ui::Rect panel{{left,top},{left+width,top+height}};
    const auto frame = [&](float x,float y,float w,float h) {
        return ui::Rect{{left+x*k,top+y*k},{left+(x+w)*k,top+(y+h)*k}};
    };
    ImGui::SetNextWindowPos({0,0}); ImGui::SetNextWindowSize(display);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,9*k);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{12*k,10*k});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{8*k,10*k});
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha,ImGui::GetStyle().Alpha*progress);
    ImGui::PushStyleColor(ImGuiCol_FrameBg,ImVec4(1,1,1,.055f));
    ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(.93f,.94f,.95f,1));
    ImGui::PushStyleColor(ImGuiCol_TextDisabled,ImVec4(.45f,.47f,.50f,1));
    ImGui::PushStyleColor(ImGuiCol_TextSelectedBg,ImGui::ColorConvertU32ToFloat4(ui::Painter{nullptr,1}.rgb(prefs.accent,.25f)));
    ImGui::Begin("##onyx-accounts",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoBackground|
        ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoScrollWithMouse|
        (interactive ? 0 : ImGuiWindowFlags_NoInputs));




    const auto body_face = ui::Painter{nullptr,1}.fitted(body_text*k);
    ImGui::PushFont(body_face.font);
    ImGui::SetWindowFontScale(body_face.size /
        std::max(.0001f, body_face.font->FontSize * body_face.font->Scale));
    AccountPainter p{{ImGui::GetWindowDrawList(),progress},delta,prefs.reduced,
        interactive && progress >= .98f,
        login_icon.get(ImGui::GetIO().Fonts->TexID,16*k*ImGui::GetIO().DisplayFramebufferScale.x)};
    p.accent=prefs.accent;
    if (glass.valid() && prefs.blur) {
        auto backdrop=p; backdrop.alpha *= .65f;
        backdrop.frosted({{0,0},display},glass.backdrop,display,glass.flip_y,0);
    }
    p.draw->AddRectFilled({0,0},display,p.color(0,0,0,.18f));


    p.draw->AddDrawCmd();
    const int sheet_vertex = p.draw->VtxBuffer.Size;
    const int sheet_command = p.draw->CmdBuffer.Size-1;
    if (prefs.shadows) { ui::Painter::ShadowCaster caster{panel,1}; p.shadows(&caster,1,shadow); }
    if (glass.valid()) {
        const int first = p.draw->VtxBuffer.Size;
        p.frosted(panel,glass.backdrop,display,glass.flip_y,18*k);


        const float uv_travel = (glass.flip_y ? -travel : travel)/display.y;
        for (int i = first; i < p.draw->VtxBuffer.Size; ++i) p.draw->VtxBuffer[i].uv.y += uv_travel;
    }
    const float tint=glass.valid() ? std::clamp(prefs.panel_opacity*.65f,.22f,.8f) : .96f;
    p.draw->AddRectFilled(panel.min,panel.max,p.rgb(0x1C1C1E,tint),18*k);
    if (prefs.borders) {
        p.draw->AddRect(panel.min,panel.max,p.white(.14f),18*k);
        p.draw->AddLine({panel.min.x+18*k,panel.min.y+k},
                        {panel.max.x-18*k,panel.min.y+k},p.white(.08f));
    }
    const auto drawn_page = shown_page;
    const char* title = drawn_page == Page::list ? "Accounts" : drawn_page == Page::add ? "Add account"
        : drawn_page == Page::proxy ? "Connection settings"
        : drawn_page == Page::store ? "Localts store" : "Account details";
    auto heading=p; heading.alpha *= content;
    icon_label(heading,frame(112,14,416,30),title,k,
        drawn_page == Page::proxy ? Icon::network : drawn_page == Page::store ? Icon::store
            : drawn_page == Page::add ? Icon::add : Icon::person,
        heading.white(.96f),20);
    p.hit("drag-accounts",frame(112,0,364,56));
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(0)) {
        offset.x += ImGui::GetIO().MouseDelta.x; offset.y += ImGui::GetIO().MouseDelta.y;
    }
    const auto back = [&] {
        accounts::submit({accounts::Action::cancel}); page=Page::list;
        awaiting_add=false; clear_input(); password.fill(0);
    };
    if (button(p,"back",drawn_page == Page::list ? "Close" : "Back",frame(24,13,88,30),k,
               ButtonStyle::quiet,drawn_page == Page::list ? Icon::close : Icon::back)) {
        if (drawn_page == Page::list || proxy_only) close(); else back();
    }
    p.draw->AddLine(frame(24,56,0,0).min,frame(616,56,0,0).min,p.white(.07f));
    if (drawn_page == Page::list) {
        ImGui::BeginDisabled(view.busy || !view.ready);
        if (button(p,"add","Add account",frame(476,13,140,30),k,ButtonStyle::primary,Icon::add)) { page=Page::add; clear_input(); }
        ImGui::EndDisabled();
    }
    const float body_y = 76.0f;
    const float body_width = 592*k;
    ImGui::SetCursorScreenPos(frame(24,body_y,0,0).min);
    ImGui::PushID(static_cast<int>(drawn_page));




    ImGui::PushStyleColor(ImGuiCol_NavCursor,ImVec4(0,0,0,0));
    ImGui::BeginChild("##account-body",{body_width,(footer_y-62-body_y)*k},ImGuiChildFlags_None,
        ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoScrollbar);

    AccountPainter body{{ImGui::GetWindowDrawList(),progress*content},delta,prefs.reduced,
        p.interactive && opened && !changing && content >= .98f,p.login};
    body.accent=prefs.accent;
    auto origin=ImGui::GetCursorScreenPos();
    if (!prefs.reduced) origin.y += (1-content)*8*k;
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha,ImGui::GetStyle().Alpha*content);
    const auto rect=[&](float x,float y,float w,float h) {
        return ui::Rect{{origin.x+x*k,origin.y+y*k},{origin.x+(x+w)*k,origin.y+(y+h)*k}};
    };
    constexpr float logical=592;
    ImGui::BeginDisabled(view.busy || !view.ready);
    if (drawn_page == Page::list) {
        if (view.accounts.empty()) {
            ui::account_icon(body.draw,Icon::person,rect(logical*.5f-14,20,0,0).min,28*k,body.white(.5f));
            body.centered_label(rect(0,68,logical,28),view.ready ? "No saved accounts" : "Loading accounts",.9f,20*k);
            ImGui::SetCursorScreenPos(rect(0,160,0,0).min); ImGui::Dummy({1,1});
        }


        for (std::size_t shown=0;shown<view.accounts.size();++shown) {
            const std::size_t i=view.accounts.size()-1-shown;
            ImGui::PushID(static_cast<int>(i));
            const auto& account=view.accounts[i];
            const float y=static_cast<float>(shown)*72;
            const auto row=rect(0,y,logical,64);
            const auto login=rect(0,y,logical-112,64);
            const bool pressed=body.hit("account",login);
            bool detail=ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right);
            const bool active=view.active==static_cast<int>(i);
            if (ImGui::IsItemVisible()) {
                const auto ink=control_painter(body);
                const float hover=body.motion("row-hover",ImGui::IsItemHovered() ? 1.0f : 0.0f);
                ink.draw->AddRectFilled(row.min,row.max,ink.white(.025f+.065f*hover),10*k);
                if (active) ink.draw->AddRectFilled(row.min,row.max,ink.accent_color(.055f),10*k);
                avatar(ink,account,rect(12,y+12,40,40),k);
                ink.label(rect(66,y+12,0,0).min,origin.x+350*k,account.name.c_str(),.95f,body_text*k);
                ink.text(rect(66,y+38,0,0).min,account_type(account),.65f,caption_text*k);
                ink.icon(active ? Icon::check : Icon::login,
                    rect(380,y+24,0,0).min,16*k,active ? ink.accent_color() : ink.rgb(0xFFFFFF));
                ink.tinted_text(rect(404,y+24,0,0).min,active ? "Current" : "Log in",
                    active ? ink.white(.85f) : ink.rgb(0xFFFFFF),body_text*k);
                ink.focus(login);
            }
            if (button(body,"details","Details",rect(logical-104,y+16,96,32),k,ButtonStyle::quiet,Icon::details)) detail=true;
            if (pressed) accounts::submit({accounts::Action::login,static_cast<int>(i)});
            if (detail) { selected=static_cast<int>(i); page=Page::detail; }
            ImGui::PopID();
        }
        if (!view.accounts.empty()) {
            ImGui::SetCursorScreenPos(rect(0,static_cast<float>(view.accounts.size())*72,0,0).min);
            ImGui::Dummy({1,1});
        }
    } else if (drawn_page == Page::add) {
        const char* tabs[]={"Offline","Access token","Refresh token","Microsoft"};
        constexpr Icon tab_icons[]{Icon::person,Icon::key,Icon::refresh,Icon::grid};
        const auto strip=rect(0,0,logical,40);
        body.draw->AddRectFilled(strip.min,strip.max,body.color(0,0,0,.12f),10*k);
        const float segment=(logical-8)/4;
        const float position=body.motion("method-position",static_cast<float>(tab),static_cast<float>(tab));
        const auto pill=rect(4+position*segment,4,segment,32);
        body.draw->AddRectFilled(pill.min,pill.max,body.white(.12f),8*k);
        for(int i=0;i<4;++i) {
            const auto cell=rect(4+i*segment,4,segment,32);
            if(button(body,tabs[i],tabs[i],cell,k,ButtonStyle::quiet,tab_icons[i])) { tab=i; clear_input(); }
        }
        const int method=tab;
        if (method != 3) {
            input(body,method==0 ? "Username" : method==1 ? "Minecraft access token" : "Microsoft refresh token",
                method==0 ? "Enter a Minecraft username" : "Paste your token",value.data(),value.size(),rect(0,68,logical,56),k,method!=0);
            if (method==0) toggle(body,"Resolve premium UUID",premium,rect(0,138,logical,32),k);
            ImGui::BeginDisabled(value[0]=='\0');
            if (button(body,"submit","Add account",rect(logical-152,method==0 ? 190 : 146,152,36),k,ButtonStyle::primary,Icon::add)) {
                accounts::Request r; r.action=method==0 ? accounts::Action::add_offline : method==1 ? accounts::Action::add_access : accounts::Action::add_refresh;
                r.value=value.data(); r.premium=premium; accounts::submit(std::move(r));
                awaiting_add=true; before_add=view.accounts.size(); clear_input();
            }
            ImGui::EndDisabled();
        } else {
            if (button(body,"sign-in","Continue with Microsoft",rect(0,68,244,36),k,ButtonStyle::primary,Icon::browser)) {
                accounts::submit({accounts::Action::browser}); awaiting_add=true; before_add=view.accounts.size();
            }
        }
        const float form_end=method==0 ? 238.0f : method==3 ? 116.0f : 194.0f;
        ImGui::SetCursorScreenPos(rect(0,form_end,0,0).min); ImGui::Dummy({1,1});
    } else if (drawn_page == Page::detail && shown_selected>=0 && shown_selected<static_cast<int>(view.accounts.size())) {
        const auto& a=view.accounts[static_cast<std::size_t>(shown_selected)];
        avatar(body,a,rect(0,0,48,48),k);
        body.label(rect(64,4,0,0).min,origin.x+logical*k,a.name.c_str(),.96f,20*k);
        body.text(rect(64,34,0,0).min,account_type(a),.65f,caption_text*k);
        body.text(rect(0,76,0,0).min,"Account ID",.65f,caption_text*k);
        body.label(rect(0,96,0,0).min,origin.x+logical*k,a.uuid.c_str(),.85f,body_text*k);
        const auto copy=[&](const char* name,const std::string& text,float x,float y) {
            ImGui::BeginDisabled(text.empty());
            if(button(body,name,name,rect(x,y,(logical-12)/2,32),k,ButtonStyle::secondary,Icon::copy)) accounts::clipboard_set(text.c_str());
            ImGui::EndDisabled();
        };
        copy("Copy username",a.name,0,132); copy("Copy UUID",a.uuid,(logical+12)/2,132);
        if(a.type!="offline") {
            copy("Copy access token",a.access,0,176); copy("Copy refresh token",a.refresh,(logical+12)/2,176);
        }
        body.draw->AddLine(rect(0,228,0,0).min,rect(logical,228,0,0).min,body.white(.07f));
        if(button(body,"login","Log in",rect(0,244,112,36),k,ButtonStyle::primary,Icon::login)) accounts::submit({accounts::Action::login,selected});
        const char* update = a.type == "access_token" ? "Validate" : a.type == "offline" ? "Update" : "Refresh";
        ImGui::BeginDisabled(a.type == "microsoft" && a.refresh.empty());
        if(button(body,"refresh",update,rect(124,244,112,36),k,ButtonStyle::secondary,
                  a.type == "access_token" ? Icon::check : Icon::refresh)) accounts::submit({accounts::Action::refresh,selected});
        ImGui::EndDisabled();
        if(button(body,"delete","Delete account",rect(logical-156,244,156,36),k,ButtonStyle::danger,Icon::trash)) {
            accounts::submit({accounts::Action::remove,selected}); page=Page::list;
        }
        ImGui::SetCursorScreenPos(rect(0,292,0,0).min); ImGui::Dummy({1,1});
    } else if (drawn_page == Page::proxy) {
        toggle(body,"Enable proxy",proxy_enabled,rect(0,0,logical,32),k);
        const auto protocols=rect(0,44,logical,40);
        body.draw->AddRectFilled(protocols.min,protocols.max,body.color(0,0,0,.12f),10*k);
        const float position=body.motion("protocol-position",static_cast<float>(protocol),static_cast<float>(protocol));

        constexpr float half=(logical-8)*.5f;
        const auto chosen=rect(4+half*position,48,half,32);
        body.draw->AddRectFilled(chosen.min,chosen.max,body.white(.12f),8*k);
        if(button(body,"socks","SOCKS5",rect(4,48,half,32),k,ButtonStyle::quiet)) protocol=0;
        if(button(body,"http","HTTP CONNECT",rect(4+half,48,half,32),k,ButtonStyle::quiet)) protocol=1;
        input(body,"Proxy address","host:port",address.data(),address.size(),rect(0,100,logical,56),k);
        input(body,"Username (optional)","Username",username.data(),username.size(),rect(0,170,280,56),k);
        input(body,"Password","Password",password.data(),password.size(),rect(312,170,280,56),k,true);
        if(button(body,"probe","Test saved proxy",rect(0,244,180,36),k,ButtonStyle::secondary,Icon::network)) accounts::submit({accounts::Action::probe});
        if(button(body,"save-proxy","Save changes",rect(logical-152,244,152,36),k,ButtonStyle::primary,Icon::check)) {
            accounts::Request r; r.action=accounts::Action::proxy;

            r.proxy={proxy_enabled,false,protocol==0 ? "socks5" : "http",address.data(),username.data(),password.data()}; accounts::submit(std::move(r));
        }
        ImGui::SetCursorScreenPos(rect(0,292,0,0).min); ImGui::Dummy({1,1});
    } else if (drawn_page == Page::store) {
        constexpr float inner=logical-8;
        input(body,"Localts API key","Paste your API key",value.data(),value.size(),rect(0,0,inner,56),k,true);
        ImGui::BeginDisabled(trim_empty(value.data()));
        if (button(body,"connect","Connect",rect(inner-160,64,160,36),k,ButtonStyle::primary,Icon::store)) {
            accounts::Request r; r.action=accounts::Action::store_connect; r.value=value.data();
            accounts::submit(std::move(r));
        }
        ImGui::EndDisabled();
        if (!view.store_last.empty()) {
            if (button(body,"copy-item","Copy purchased item",rect(0,64,220,36),k,ButtonStyle::secondary,Icon::copy))
                accounts::clipboard_set(view.store_last.c_str());
        }
        body.draw->AddLine(rect(0,112,0,0).min,rect(inner,112,0,0).min,body.white(.07f));
        if (view.store_ready) {

            const char* stabs[]={"Products","Orders"};
            const auto strip=rect(0,120,236,36);
            body.draw->AddRectFilled(strip.min,strip.max,body.color(0,0,0,.12f),10*k);
            const float seg=(236-8)/2;
            const float pos=body.motion("store-tab",static_cast<float>(store_tab),static_cast<float>(store_tab));
            const auto pill=rect(4+pos*seg,124,seg,28);
            body.draw->AddRectFilled(pill.min,pill.max,body.white(.12f),8*k);
            for (int i=0;i<2;++i)
                if (button(body,stabs[i],stabs[i],rect(4+i*seg,124,seg,28),k,ButtonStyle::quiet,
                           i==0?Icon::store:Icon::grid)) {
                    store_tab=i;
                    if (i==1) accounts::submit({accounts::Action::store_orders});
                }
            char summary[128];
            std::snprintf(summary,sizeof summary,"%s  -  %lld credits",
                view.store_user.empty() ? "Signed in" : view.store_user.c_str(),
                static_cast<long long>(view.store_balance));
            body.label(rect(252,130,0,0).min,origin.x+(inner-116)*k,summary,.7f,caption_text*k);
            if (store_tab==0) {
                if (view.products.empty())
                    body.text(rect(0,178,0,0).min,"No products are available right now.",.6f,caption_text*k);
                for (std::size_t i=0;i<view.products.size();++i) {
                    ImGui::PushID(static_cast<int>(i));
                    const auto& product=view.products[i];
                    const float y=172+static_cast<float>(i)*72;
                    const auto row=rect(0,y,inner,64);
                    if (ImGui::IsRectVisible(row.min,row.max)) {
                        body.draw->AddRectFilled(row.min,row.max,body.white(.025f),10*k);
                        body.label(rect(16,y+12,0,0).min,origin.x+(inner-120)*k,product.name.c_str(),.95f,body_text*k);
                        char meta[160];
                        std::snprintf(meta,sizeof meta,"%s  -  %lld cr  -  %lld in stock",
                            product.category.empty() ? product.type.c_str() : product.category.c_str(),
                            static_cast<long long>(product.price),static_cast<long long>(product.stock));
                        body.text(rect(16,y+38,0,0).min,meta,.6f,caption_text*k);
                        ImGui::BeginDisabled(product.stock<=0);
                        if (button(body,"buy","Buy",rect(inner-104,y+16,96,32),k,ButtonStyle::primary,Icon::store)) {
                            accounts::Request r; r.action=accounts::Action::store_buy; r.value=product.id; r.count=1;
                            accounts::submit(std::move(r)); store_buying=true;
                        }
                        ImGui::EndDisabled();
                    }
                    ImGui::PopID();
                }
                ImGui::SetCursorScreenPos(rect(0,172+static_cast<float>(view.products.size())*72,0,0).min);
                ImGui::Dummy({1,1});
            } else {
                if (button(body,"refresh-orders","Refresh",rect(inner-104,120,104,36),k,ButtonStyle::quiet,Icon::refresh))
                    accounts::submit({accounts::Action::store_orders});
                if (view.orders.empty())
                    body.text(rect(0,178,0,0).min,"No orders yet, or press Refresh.",.6f,caption_text*k);
                for (std::size_t i=0;i<view.orders.size();++i) {
                    ImGui::PushID(static_cast<int>(1000+i));
                    const auto& order=view.orders[i];
                    const float y=172+static_cast<float>(i)*72;
                    const auto row=rect(0,y,inner,64);
                    if (ImGui::IsRectVisible(row.min,row.max)) {
                        body.draw->AddRectFilled(row.min,row.max,body.white(.025f),10*k);
                        body.label(rect(16,y+12,0,0).min,origin.x+(inner-120)*k,
                            order.product.empty()?order.id.c_str():order.product.c_str(),.95f,body_text*k);
                        char meta[128];
                        std::snprintf(meta,sizeof meta,"%s  -  %s",
                            order.status.empty()?"?":order.status.c_str(),order.id.c_str());
                        body.text(rect(16,y+38,0,0).min,meta,.6f,caption_text*k);
                        ImGui::BeginDisabled(order.content.empty());
                        if (button(body,"login-order","Login",rect(inner-104,y+16,96,32),k,ButtonStyle::primary,Icon::login)) {
                            accounts::Request r; r.action=accounts::Action::store_login; r.value=order.content;
                            accounts::submit(std::move(r)); store_buying=true;
                        }
                        ImGui::EndDisabled();
                    }
                    ImGui::PopID();
                }
                ImGui::SetCursorScreenPos(rect(0,172+static_cast<float>(view.orders.size())*72,0,0).min);
                ImGui::Dummy({1,1});
            }
        } else {
            body.text(rect(0,124,0,0).min,"Connect with your API key to browse products and buy accounts.",
                .6f,caption_text*k);
            ImGui::SetCursorScreenPos(rect(0,168,0,0).min); ImGui::Dummy({1,1});
        }
    }
    ImGui::EndDisabled();
    ImGui::PopStyleVar();
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopID();
    slide(body.draw,0,0,travel);



    p.draw->AddLine(frame(24,footer_y-16,0,0).min,frame(616,footer_y-16,0,0).min,p.white(.07f));
    const bool browser_wait=view.busy && !view.url.empty();
    const float status_width=view.busy ? (browser_wait ? 284.0f : 482.0f) : 574.0f;
    const bool status_shown=!view.message.empty() && (view.error || view.busy);

    const float spinner_room=view.busy && !view.error ? 6.0f : 0.0f;
    const auto message_rect=frame(40+spinner_room,footer_y-56,status_width-spinner_room,32);
    if (status_shown) {
        if (view.busy && !view.error)
            spinner(p,frame(30,footer_y-40,0,0).min,6*k,k,p.accent_color(.9f));
        else
            p.draw->AddCircleFilled(frame(28,footer_y-40,0,0).min,3*k,
                view.error ? p.rgb(0xF29A9A) : p.white(.3f));
        status_message(p,message_rect,view.message.c_str(),k,view.error);
    }

    if (p.interactive && status_shown && ImGui::IsMouseHoveringRect(message_rect.min,message_rect.max)) {
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize()*36);
        ImGui::TextUnformatted(view.message.c_str());
        ImGui::PopTextWrapPos(); ImGui::EndTooltip();
    }
    p.interactive = p.interactive && opened;
    if (view.busy) {
        if (browser_wait && button(p,"copy-link","Copy sign-in link",frame(334,footer_y-56,188,32),k,ButtonStyle::secondary,Icon::copy))
            accounts::clipboard_set(view.url.c_str());
        if (button(p,"cancel-login","Cancel",frame(534,footer_y-56,82,32),k,ButtonStyle::quiet,Icon::close))
            accounts::submit({accounts::Action::cancel});
    }
    p.text(frame(24,footer_y-2,0,0).min,"Current session",.6f,caption_text*k);
    p.label(frame(24,footer_y+16,0,0).min,left+184*k,
        view.session.empty() ? "Launcher account" : view.session.c_str(),.9f,body_text*k);
    ImGui::BeginDisabled(view.busy || !view.ready);
    if(button(p,"localts","Localts",frame(210,footer_y,120,32),k,ButtonStyle::quiet,Icon::store)) {
        page=Page::store; store_tab=0; awaiting_add=false; clear_input();
        std::snprintf(value.data(),value.size(),"%s",view.store_key.c_str());
    }
    if(button(p,"proxy-settings","Proxy",frame(338,footer_y,120,32),k,ButtonStyle::quiet,Icon::network)) {
        page=Page::proxy; awaiting_add=false; clear_input();
        proxy_enabled=view.proxy.enabled; protocol=view.proxy.protocol=="http" ? 1 : 0;
        std::snprintf(address.data(),address.size(),"%s",view.proxy.address.c_str());
        std::snprintf(username.data(),username.size(),"%s",view.proxy.username.c_str());
        std::snprintf(password.data(),password.size(),"%s",view.proxy.password.c_str());
    }
    ImGui::BeginDisabled(!view.can_restore);
    if(button(p,"restore","Restore",frame(466,footer_y,150,32),k,ButtonStyle::secondary,Icon::refresh)) accounts::submit({accounts::Action::restore});
    ImGui::EndDisabled(); ImGui::EndDisabled();
    slide(p.draw,sheet_vertex,sheet_command,travel);
    ImGui::PopFont();
    ImGui::End(); ImGui::PopStyleColor(4); ImGui::PopStyleVar(6);
}
}
