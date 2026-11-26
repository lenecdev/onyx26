#pragma once
#include "module_manager.hpp"
#include "gameplay/scaffold/config.hpp"
#include <functional>

namespace onyx {
class ScaffoldModule final:public Module {
    using Config=gameplay::scaffold::Config;
    struct Field {
        std::function<void(Config&,const SettingValue&)> read;
        std::function<bool(const Config&)> visible;
    };
    std::vector<Field> fields_;
    std::uint32_t epoch_{};
    void on_enable() override {++epoch_;}
    void on_disable() override {++epoch_;}
    static std::vector<std::string> options(std::string_view text) {
        std::vector<std::string> out;
        while(true) {const auto end=text.find('|');out.emplace_back(text.substr(0,end));if(end==text.npos)break;text.remove_prefix(end+1);}
        return out;
    }
    template<class Getter,class Visible> void boolean(std::string id,std::string label,Getter field,Visible visible) {
        Config defaults;settings.push_back({std::move(id),std::move(label),BooleanSetting{field(defaults)}});
        fields_.push_back({[field](Config& c,const SettingValue& value){field(c)=std::get<BooleanSetting>(value).value;},visible});
    }
    template<class Getter,class Visible> void number(std::string id,std::string label,Getter field,double low,double high,double step,Visible visible) {
        Config defaults;settings.push_back({std::move(id),std::move(label),NumberSetting{double(field(defaults)),low,high,step}});
        fields_.push_back({[field](Config& c,const SettingValue& value){field(c)=static_cast<std::remove_reference_t<decltype(field(c))>>(std::get<NumberSetting>(value).value());},visible});
    }
    template<class Getter,class Visible> void select(std::string id,std::string label,Getter field,const char* choices,Visible visible) {
        Config defaults;settings.push_back({std::move(id),std::move(label),SelectSetting{options(choices),size_t(field(defaults))}});
        fields_.push_back({[field](Config& c,const SettingValue& value){field(c)=static_cast<std::remove_reference_t<decltype(field(c))>>(std::get<SelectSetting>(value).value());},visible});
    }
    template<class Getter,class Visible> void multi(std::string id,std::string label,Getter field,const char* choices,Visible visible) {
        Config defaults;auto values=options(choices);std::vector<bool> selected(values.size());
        for(size_t i=0;i<values.size();++i)selected[i]=(field(defaults)&(1u<<i))!=0;
        settings.push_back({std::move(id),std::move(label),MultiSelectSetting{values,selected}});
        fields_.push_back({[field](Config& c,const SettingValue& value){unsigned mask=0;const auto& v=std::get<MultiSelectSetting>(value);for(size_t i=0;i<v.options().size();++i)if(v.selected(i))mask|=1u<<i;field(c)=mask;},visible});
    }
    template<class Getter,class Visible> void list(std::string id,std::string label,Getter field,Visible visible) {
        Config defaults;auto names=field(defaults);
        settings.push_back({std::move(id),std::move(label),MultiSelectSetting{names,std::vector<bool>(names.size(),true),true}});
        fields_.push_back({[field](Config& c,const SettingValue& value){field(c)=std::get<MultiSelectSetting>(value).names();},visible});
    }
public:
    ScaffoldModule():Module("scaffold","Scaffold",Category::Player) {
        using namespace gameplay::scaffold;
#define G(path) [](Config& c)->auto& {return c.path;}
#define V(condition) [](const Config& c) { (void)c;return condition; }
#define B(path,label,visible) boolean(#path,label,G(path),V(visible));
#define N(path,label,low,high,step,visible) number(#path,label,G(path),low,high,step,V(visible));
#define R(path,label,low,high,step,visible) N(path.min,label " min",low,high,step,visible) N(path.max,label " max",low,high,step,visible)
#define S(path,label,choices,visible) select(#path,label,G(path),choices,V(visible));
#define M(path,label,choices,visible) multi(#path,label,G(path),choices,V(visible));
#define L(path,label,visible) list(#path,label,G(path),V(visible));
#include "scaffold_settings.inc"
#undef L
#undef M
#undef S
#undef R
#undef N
#undef B
#undef V
#undef G
    }
    Config snapshot() const {
        Config c;c.enabled=enabled();c.epoch=epoch_;
        for(size_t i=0;i<fields_.size();++i)fields_[i].read(c,settings[i].value);
        return c;
    }
    bool setting_visible(std::string_view id) const override {
        for(size_t i=0;i<settings.size();++i)if(settings[i].id==id)return fields_[i].visible(snapshot());
        return false;
    }
    void block_catalogue(const std::vector<std::string>& names) {
        for(auto& s:settings)if(auto* list=std::get_if<MultiSelectSetting>(&s.value);list && list->named())list->catalogue(names);
    }
};
}
