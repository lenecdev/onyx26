#include "aura.hpp"
#include <atomic>
#include <cmath>
#include <cstdio>
#include <type_traits>

namespace onyx::gameplay {
std::atomic<int> g_diag_left{0};
Runtime& runtime() { static auto* value = new Runtime; return *value; }
namespace {



template<class R, class F> R boundary(JNIEnv* env, R fallback, F&& action) noexcept {
    auto& s = runtime();
    std::lock_guard lock(s.mutex);
    if (env->ExceptionCheck() || !s.bindings.type) return fallback;
    if (env->PushLocalFrame(256) != JNI_OK) return fallback;
    Api g{env,s.bindings};
    R result = fallback;
    try { result = action(s,g); }
    catch (const JavaError& error) {
        if (error.error) { env->Throw(error.error.get()); env->ExceptionDescribe(); env->ExceptionClear(); }
        s.fail(g);
    } catch (const std::exception& error) { std::fprintf(stderr,"[onyx] Gameplay: %s\n",error.what()); s.fail(g); }
    catch (...) { s.fail(g); }
    if constexpr (std::is_pointer_v<R>) return static_cast<R>(env->PopLocalFrame(result));
    else { env->PopLocalFrame(nullptr); return result; }
}
template<class F> void boundary(JNIEnv* env, F&& action) noexcept {
    boundary<int>(env,0,[&](Runtime& s, Api& g) { action(s,g); return 0; });
}
void JNICALL start(JNIEnv* env,jclass) { boundary(env,[](Runtime& s,Api&) { s.start(); }); }
void JNICALL gameTick(JNIEnv* env,jclass) { boundary(env,[](Runtime& s,Api& g) { s.gameTick(g); }); }
void JNICALL tick(JNIEnv* env,jclass,jobject e) { boundary(env,[&](Runtime& s,Api& g) { s.tick(g,e); }); }
void JNICALL sendPre(JNIEnv* env,jclass,jobject e) { boundary(env,[&](Runtime& s,Api& g) { s.sendPre(g,e); }); }
jobject JNICALL projectileRotation(JNIEnv* env,jclass,jobject entity,jobject stack,jfloat partial) {
    return boundary<jobject>(env,nullptr,[&](Runtime& s,Api& g) -> jobject {
        auto aim=s.projectilePreview(g,entity,stack,partial);
        if(!aim)return nullptr;
        const float alpha=std::clamp(partial,0.f,1.f);
        jfloat values[]{static_cast<float>(aim->yaw),static_cast<float>(aim->pitch),0,0,0,
            static_cast<float>(s.projectilePreviousSpeed+(s.projectileSpeed-s.projectilePreviousSpeed)*alpha),
            static_cast<float>(s.projectileTargetId),
            static_cast<float>(s.projectilePreviousFlightTicks+(s.projectileFlightTicks-s.projectilePreviousFlightTicks)*alpha)};
        for(int i=0;i<3;++i)values[i+2]=static_cast<float>(s.projectilePreviousInherited[i]+(s.projectileInherited[i]-s.projectilePreviousInherited[i])*alpha);
        auto result=env->NewFloatArray(8);check(env);
        if(result)env->SetFloatArrayRegion(result,0,8,values);
        check(env);return result;
    });
}
jboolean JNICALL bedMining(JNIEnv* env,jclass) { return boundary<bool>(env,false,[](Runtime& s,Api& g) { return s.scaffoldLocal(g,s.owner) && s.bedbreaker.owns(); }); }
jfloat JNICALL sendYaw(JNIEnv* env,jclass,jfloat v,jobject e) { return boundary<float>(env,v,[&](Runtime& s,Api& g) { if(auto aim=s.bedAim(g,e))return static_cast<float>(aim->yaw);return s.rotates(g,e) ? s.rotation.yaw : v; }); }
jfloat JNICALL sendPitch(JNIEnv* env,jclass,jfloat v,jobject e) { return boundary<float>(env,v,[&](Runtime& s,Api& g) { if(auto aim=s.bedAim(g,e))return static_cast<float>(aim->pitch);return s.rotates(g,e) ? s.rotation.pitch : v; }); }
jfloat JNICALL moveYaw(JNIEnv* env,jclass,jfloat v,jobject e) { return boundary<float>(env,v,[&](Runtime& s,Api& g) { auto aim=s.scaffoldAim(g,e,true);if(!aim)aim=s.bedAim(g,e,true);if(!aim)aim=s.safewalkAim(g,e);if(aim)return static_cast<float>(aim->yaw);return s.movement(g,e) ? s.rotation.yaw : v; }); }
jfloat JNICALL movePitch(JNIEnv* env,jclass,jfloat v,jobject e) { return boundary<float>(env,v,[&](Runtime& s,Api& g) { auto aim=s.scaffoldAim(g,e,true);if(!aim)aim=s.bedAim(g,e,true);if(aim)return static_cast<float>(aim->pitch);return s.movement(g,e) ? s.rotation.pitch : v; }); }
jobject JNICALL look(JNIEnv* env,jclass,jobject v,jobject e) { return boundary<jobject>(env,v,[&](Runtime& s,Api& g) { auto aim=s.scaffoldAim(g,e,true);if(!aim)aim=s.bedAim(g,e,true);if(aim)return g.call("view",e,static_cast<float>(aim->pitch),static_cast<float>(aim->yaw));return s.movement(g,e) ? g.call("view",s.owner.value,s.rotation.pitch,s.rotation.yaw) : v; }); }
jboolean JNICALL sprint(JNIEnv* env,jclass,jboolean v) { return boundary<bool>(env,v,[&](Runtime& s,Api& g) { if(s.scaffoldLocal(g,s.owner))return v && s.scaffold.sprint(g,s.owner,true,false) && !(s.active(g) && s.stopSprint(g));return bool(v); }); }
jboolean JNICALL stopSprint(JNIEnv* env,jclass,jboolean v) { return boundary<bool>(env,v,[&](Runtime& s,Api& g) { if(s.scaffoldLocal(g,s.owner) && s.scaffold.active())return v || !s.scaffold.sprint(g,s.owner,true,false);return v || (s.active(g) && s.stopSprint(g)); }); }
void JNICALL afterJump(JNIEnv* env,jclass,jobject e) {boundary(env,[&](Runtime& s,Api& g){if(s.scaffoldLocal(g,e))s.scaffold.afterJump(g,e);});}
jboolean JNICALL safeWalk(JNIEnv* env,jclass,jboolean v,jobject e) {return boundary<bool>(env,v,[&](Runtime& s,Api& g){
    if(!s.scaffoldLocal(g,e)) { s.safewalk.edge=false; return bool(v); }

    const bool scaffold=s.scaffold.safeWalk(g,e,v);
    s.safewalk.edge=!v && !scaffold && s.safewalk.clamps();
    return scaffold || s.safewalk.clamps();
});}




jboolean JNICALL edgeFall(JNIEnv* env,jclass,jboolean v,jobject e,jdouble dx,jdouble dz,jdouble) {
    return boundary<bool>(env,v,[&](Runtime& s,Api& g){
        if(!v || !s.safewalk.edge || !s.scaffoldLocal(g,e))return bool(v);
        return g.call<bool>("swEdgeFall",e,static_cast<double>(dx),static_cast<double>(dz),s.safewalk.config.fallDistance);
    });
}


jdouble JNICALL noSlowWater(JNIEnv* env,jclass,jdouble v,jobject e) {return boundary<double>(env,v,[&](Runtime& s,Api& g){
    if(!s.noslowLocal(g,e,NoSlow::Source::Water))return static_cast<double>(v);
    return NoSlow::waterEfficiency(v,g.call<bool>("nsOnGround",e));
});}
jfloat JNICALL noSlowLava(JNIEnv* env,jclass,jfloat v,jobject e) {return boundary<float>(env,v,[&](Runtime& s,Api& g){
    if(!s.noslowLocal(g,e,NoSlow::Source::Lava))return static_cast<float>(v);
    return NoSlow::lavaSpeed(v,g.call<float>("nsSpeed",e));
});}
jboolean JNICALL noSlowStuck(JNIEnv* env,jclass,jobject e,jobject state) {return boundary<bool>(env,false,[&](Runtime& s,Api& g){
    const std::uint32_t any=NoSlow::Source::Cobweb|NoSlow::Source::Berry|NoSlow::Source::PowderSnow;
    if(!s.noslowLocal(g,e,any) || !s.noslow.skipsStuck(g.call<int>("nsStuckKind",state)))return false;
    g.call<void>("nsResetFall",e);
    return true;
});}
jfloat JNICALL noSlowSpeed(JNIEnv* env,jclass,jfloat v,jobject e) {return boundary<float>(env,v,[&](Runtime& s,Api& g){
    if(!(v<1) || !s.noslowLocal(g,e,NoSlow::Source::SoulSand|NoSlow::Source::Honey))return static_cast<float>(v);
    return s.noslow.skipsSpeed(g.call<int>("nsSlowBlock",e)) ? 1.f : static_cast<float>(v);
});}
jfloat JNICALL noSlowJump(JNIEnv* env,jclass,jfloat v,jobject e) {return boundary<float>(env,v,[&](Runtime& s,Api& g){
    if(!(v<1) || !s.noslowLocal(g,e,NoSlow::Source::Honey))return static_cast<float>(v);
    return g.call<int>("nsSlowBlock",e)==2 ? 1.f : static_cast<float>(v);
});}
jboolean JNICALL noSlowCareful(JNIEnv* env,jclass,jboolean v,jobject e) {return boundary<bool>(env,v,[&](Runtime& s,Api& g){
    if(v || !s.noslowLocal(g,e,NoSlow::Source::Slime))return bool(v);
    return g.call<bool>("nsOnSlime",e);
});}
jboolean JNICALL noSlowPush(JNIEnv* env,jclass,jboolean v,jobject e) {return boundary<bool>(env,v,[&](Runtime& s,Api& g){
    return v && !s.noslowLocal(g,e,NoSlow::Source::Currents);
});}
jboolean JNICALL noSlowBubble(JNIEnv* env,jclass,jobject e,jboolean inside) {return boundary<bool>(env,false,[&](Runtime& s,Api& g){
    if(!s.noslowLocal(g,e,NoSlow::Source::Bubbles))return false;
    if(inside)g.call<void>("nsResetFall",e);
    return true;
});}
jboolean JNICALL networkSprint(JNIEnv* env,jclass,jboolean v,jobject e) {return boundary<bool>(env,v,[&](Runtime& s,Api& g){
    if(!s.scaffoldLocal(g,e))return bool(v);

    return s.scaffold.sprint(g,e,v,true) && !s.nohunger.hidesSprint(g,e,s.scaffold.active());
});}
jboolean JNICALL omniSprint(JNIEnv* env,jclass,jboolean v,jobject e) {return boundary<bool>(env,v,[&](Runtime& s,Api& g){return s.scaffoldLocal(g,e)?s.scaffold.omni(g,e,v):v;});}
jint JNICALL scaffoldSlot(JNIEnv* env,jclass,jint v,jobject inventory) {return boundary<int>(env,v,[&](Runtime& s,Api& g){
    if(!s.scaffold.active() || !s.scaffoldLocal(g,s.owner))return v;
    return g.same(inventory,g.call("scInventory",s.owner.value))?s.scaffold.slot(v):v;
});}




jfloat JNICALL tickMspt(JNIEnv* env,jclass,jfloat v) {
    return boundary<float>(env,v,[&](Runtime& s,Api&) {
        const double factor=s.scaffold.timerFactor();
        if(!std::isfinite(factor) || factor<=0 || !(v>0))return static_cast<float>(v);
        const double scaled=v/factor;
        return std::isfinite(scaled) && scaled>0 ? static_cast<float>(scaled) : static_cast<float>(v);
    });
}
jobject JNICALL input(JNIEnv* env,jclass,jobject v) { return boundary<jobject>(env,v,[&](Runtime& s,Api& g) { return s.input(g,v); }); }
void JNICALL releaseUse(JNIEnv* env,jclass,jobject mode,jobject player) {
    boundary(env,[&](Runtime& s,Api& g) { if (!s.local(g,player) || !s.block.enforced.value) g.call<void>("release",mode,player); });
}
jfloat JNICALL networkYaw(JNIEnv* env,jclass,jfloat v,jobject e) {
    return boundary<float>(env,v,[&](Runtime& s,Api& g) {
        if (!g.call<bool>("sameThread")) return v;
        if(auto aim=s.scaffoldAim(g,e))return static_cast<float>(aim->yaw);
        if(auto aim=s.bedAim(g,e))return static_cast<float>(aim->yaw);

        if(auto aim=s.safewalkAim(g,e))return static_cast<float>(aim->yaw);
        return s.rotates(g,e) ? s.rotation.yaw : v;
    });
}
jfloat JNICALL networkPitch(JNIEnv* env,jclass,jfloat v,jobject e) {
    return boundary<float>(env,v,[&](Runtime& s,Api& g) {
        if (!g.call<bool>("sameThread")) return v;
        if(auto aim=s.scaffoldAim(g,e))return static_cast<float>(aim->pitch);
        if(auto aim=s.bedAim(g,e))return static_cast<float>(aim->pitch);
        return s.rotates(g,e) ? s.rotation.pitch : v;
    });
}
jboolean JNICALL outgoing(JNIEnv* env,jclass,jobject connection,jobject p,jobject listener,jboolean flush) {
    return boundary<bool>(env,false,[&](Runtime& s,Api& g) {
        if(!g.call<bool>("sameThread") || !s.tracking(g) || !s.world.value)return false;



        if(s.velocity.countering)return false;



        if(s.host.aimbot && !s.projectileSending) {
            const bool use=g.call<bool>("usePacket",p);
            const bool release=!use && g.call<bool>("projectileRelease",p);
            if(use || release) {
                s.projectileSending=true;
                try {
                    if(s.projectileActive) { s.projectileActive=false; s.rotation.reset(); }
                    if(s.aimbotTick(g,use?g.call("projectileHand",p):nullptr)) {



                        g.call<void>("scSendRotation",s.owner.value,s.rotation.yaw,s.rotation.pitch);
                        if(s.projectileHasTarget && ((use && s.projectileItem!=3 && s.projectileItem!=6)
                            || (release && (s.projectileItem==3 || s.projectileItem==6))))
                            g.call<void>("projectileShot",s.projectileItem);
                        if(use) {
                            auto packet=g.call("projectileUse",p,s.rotation.yaw,s.rotation.pitch);
                            g.call<void>("scSendHeld",connection,packet,listener,bool(flush));
                            s.projectileSending=false;
                            return true;
                        }
                    }
                    s.projectileSending=false;
                } catch(...) { s.projectileSending=false; throw; }
            }
        }


        if(s.nohunger.outgoing(g,s.owner.value,connection,p,listener,flush,s.scaffold.active()))return true;

        if(s.hitsound.config.enabled && (s.hitsound.config.all || s.hitsound.config.tracksHits()))
            if(const int hit=g.call<int>("attackTarget",p); hit>=0) s.hitsound.swung(g,hit,g.call<jlong>("nanoTime"),false);

        if(s.particles.config.enabled)
            if(const int hit=g.call<int>("attackTarget",p); hit>=0) s.particles.hit(g,hit,g.call<jlong>("nanoTime"));
        if((s.scaffold.hidesSwingPacket() || s.bedbreaker.hideSwingPacket) && g.call<bool>("scSwingPacketType",p))return true;


        if(s.stasis.outgoing(g,s.owner.value,connection,p,listener,flush))return true;
        if(s.watchdogOutgoing(g,connection,p,listener,flush))return true;
        if (s.scaffold.active() && s.scaffold.outgoing(g,connection,p,listener,flush)) return true;
        return false;
    });
}
jboolean JNICALL receive(JNIEnv* env,jclass,jobject p,jobject listener) {
    return boundary<bool>(env,false,[&](Runtime& s,Api& g) {



        if (!g.call<bool>("sameThread")) return false;
        if(s.packetLogging && g.call<bool>("gameListener",listener))s.logPackets(g,p);
        if(s.tracking(g) && s.world.value && g.call<bool>("gameListener",listener)) {
            s.stasis.receive(g,s.owner.value,p);
            s.nofall.receive(g,s.owner.value,p);
        }

        if (s.next.pending) {
            try { if (s.next.receive(g,s.host,p)) return true; }
            catch (...) { s.next.pending = false; if (g.env->ExceptionCheck()) g.env->ExceptionClear(); }
        }
        const bool gameplayPacket=s.tracking(g) && s.world.value && g.call<bool>("gameListener",listener);
        jobject counterTarget{};
        bool velocityImpulse{};
        if(gameplayPacket) {
            s.velocity.observe(g,s.owner.value,p);
            velocityImpulse=s.velocity.impulse(g,s.owner.value,p);
            if(velocityImpulse)
                counterTarget=s.velocity.findTarget(g,s.owner.value,[&](jobject candidate) {
                    return !g.call<bool>("isPlayer",candidate) || !s.teammate(g,candidate);
                });
        }


        if (s.scaffold.holdingPackets() && s.tracking(g)
            && g.call<bool>("gameListener",listener) && g.call<bool>("positionPacket",p)) s.scaffold.flushPackets(g);



        if(counterTarget && s.lag.backtrack.holding)s.lag.backtrack.flush(g);
        if (s.lagReceive(g,p,listener)) {
            if(counterTarget)g.env->DeleteLocalRef(counterTarget);
            return true;
        }
        if(counterTarget) {
            const bool handled=s.velocity.receive(g,s.owner.value,p,listener,counterTarget);
            g.env->DeleteLocalRef(counterTarget);
            if(handled)return true;
        }
        if (gameplayPacket) {
            g.call<void>("projectileFeedbackPacket",p);
            s.bedbreaker.receive(g,p);


            if (s.hitsound.inspecting() && s.hitsound.received(g,s.owner,p,listener)) return true;

            if (s.particles.config.enabled)
                if (const int id=g.call<int>("critAnimation",p); id>=0 && s.particles.owns(id,g.call<jlong>("nanoTime"))) return true;
        }
        return false;
    });
}
jboolean JNICALL vanillaCrit(JNIEnv* env,jclass,jobject target) {
    return boundary<bool>(env,false,[&](Runtime& s,Api& g) {
        return s.particles.config.enabled && g.call<bool>("sameThread") && s.tracking(g)
            && s.particles.owns(g.call<int>("id",target),g.call<jlong>("nanoTime"));
    });
}
void JNICALL packet(JNIEnv* env,jclass,jobject p) { boundary(env,[&](Runtime& s,Api& g) { s.packet(g,p); }); }
void JNICALL position(JNIEnv* env,jclass,jobject p) { boundary(env,[&](Runtime& s,Api& g) { s.position(g,p); }); }
jfloat JNICALL blockSpeedFactor(JNIEnv* env,jclass,jobject e) { return boundary<float>(env,1,[&](Runtime& s,Api& g) { return s.blockSpeedFactor(g,e); }); }
void JNICALL postTick(JNIEnv* env,jclass,jobject p) { boundary(env,[&](Runtime& s,Api& g) { s.postTick(g,p); }); }
void JNICALL model(JNIEnv* env,jclass,jobject p,jobject state,jfloat partial) { boundary(env,[&](Runtime& s,Api& g) { s.model(g,p,state,partial); }); }
jboolean JNICALL wantsBlockVisual(JNIEnv* env,jclass) { return boundary<bool>(env,false,[](Runtime& s,Api& g) { return s.wantsBlockVisual(g); }); }
jint JNICALL blockIntent(JNIEnv* env,jclass,jobject p,jobject hand,jobject stack) { return boundary<int>(env,0,[&](Runtime& s,Api& g) { return s.blockIntent(g,p,hand,stack); }); }
void JNICALL blockPose(JNIEnv* env,jclass,jobject p,jobject hand,jobject stack,jfloat swing,jobject pose) { boundary(env,[&](Runtime& s,Api& g) { s.blockPose(g,p,hand,stack,swing,pose); }); }
jstring JNICALL friendCommand(JNIEnv* env,jclass,jstring line) {
    return static_cast<jstring>(boundary<jobject>(env,nullptr,[&](Runtime& s,Api& g) -> jobject {
        try { return g.text(s.friends.command(g,s.host,g.string(line))); }
        catch (const JavaError& error) { return g.text(u"Friend command failed: " + g.string(g.call("errorText",error.error.get()))); }
        catch (const std::exception&) { return g.text("Friend command failed: native storage error"); }
    }));
}
void JNICALL worldChange(JNIEnv* env,jclass) { boundary(env,[](Runtime& s,Api& g) { if (s.config && g.call<bool>("sameThread")) { if(s.host.resetActivityBinds)s.host.resetActivityBinds();s.detach(g); } }); }
void JNICALL requestStop(JNIEnv* env,jclass) { boundary(env,[](Runtime& s,Api& g) { s.stopped = true; g.call<void>("enqueueCleanup"); }); }
void JNICALL shutdown(JNIEnv* env,jclass) { boundary(env,[](Runtime& s,Api& g) { s.shutdown(g); }); }
void JNICALL cleanupPending(JNIEnv* env,jclass) { boundary(env,[](Runtime& s,Api& g) { if (s.stopped) s.shutdown(g); }); }
#define NATIVE(name, signature) {const_cast<char*>(#name), const_cast<char*>(signature), reinterpret_cast<void*>(name)}
JNINativeMethod methods[]{
    NATIVE(projectileRotation,"(Ljava/lang/Object;Ljava/lang/Object;F)[F"),
    NATIVE(start,"()V"), NATIVE(gameTick,"()V"), NATIVE(tick,"(Ljava/lang/Object;)V"), NATIVE(bedMining,"()Z"),
    NATIVE(afterJump,"(Ljava/lang/Object;)V"), NATIVE(safeWalk,"(ZLjava/lang/Object;)Z"),
    NATIVE(edgeFall,"(ZLjava/lang/Object;DDD)Z"),
    NATIVE(noSlowWater,"(DLjava/lang/Object;)D"), NATIVE(noSlowLava,"(FLjava/lang/Object;)F"),
    NATIVE(noSlowStuck,"(Ljava/lang/Object;Ljava/lang/Object;)Z"), NATIVE(noSlowSpeed,"(FLjava/lang/Object;)F"),
    NATIVE(noSlowJump,"(FLjava/lang/Object;)F"), NATIVE(noSlowCareful,"(ZLjava/lang/Object;)Z"),
    NATIVE(noSlowPush,"(ZLjava/lang/Object;)Z"), NATIVE(noSlowBubble,"(Ljava/lang/Object;Z)Z"),
    NATIVE(networkSprint,"(ZLjava/lang/Object;)Z"), NATIVE(omniSprint,"(ZLjava/lang/Object;)Z"),
    NATIVE(scaffoldSlot,"(ILjava/lang/Object;)I"),
    NATIVE(sendPre,"(Ljava/lang/Object;)V"), NATIVE(sendYaw,"(FLjava/lang/Object;)F"), NATIVE(sendPitch,"(FLjava/lang/Object;)F"),
    NATIVE(moveYaw,"(FLjava/lang/Object;)F"), NATIVE(movePitch,"(FLjava/lang/Object;)F"),
    NATIVE(look,"(Lnet/minecraft/world/phys/Vec3;Ljava/lang/Object;)Lnet/minecraft/world/phys/Vec3;"),
    NATIVE(sprint,"(Z)Z"), NATIVE(stopSprint,"(Z)Z"),
    NATIVE(input,"(Lnet/minecraft/world/entity/player/Input;)Lnet/minecraft/world/entity/player/Input;"),
    NATIVE(tickMspt,"(F)F"),
    NATIVE(releaseUse,"(Ljava/lang/Object;Ljava/lang/Object;)V"), NATIVE(packet,"(Ljava/lang/Object;)V"), NATIVE(position,"(Ljava/lang/Object;)V"),
    NATIVE(outgoing,"(Ljava/lang/Object;Ljava/lang/Object;Ljava/lang/Object;Z)Z"), NATIVE(receive,"(Ljava/lang/Object;Ljava/lang/Object;)Z"),
    NATIVE(vanillaCrit,"(Ljava/lang/Object;)Z"),
    NATIVE(networkYaw,"(FLjava/lang/Object;)F"), NATIVE(networkPitch,"(FLjava/lang/Object;)F"),
    NATIVE(blockSpeedFactor,"(Lnet/minecraft/world/entity/Entity;)F"), NATIVE(postTick,"(Ljava/lang/Object;)V"),
    NATIVE(model,"(Ljava/lang/Object;Ljava/lang/Object;F)V"), NATIVE(wantsBlockVisual,"()Z"),
    NATIVE(blockPose,"(Ljava/lang/Object;Ljava/lang/Object;Ljava/lang/Object;FLjava/lang/Object;)V"), NATIVE(blockIntent,"(Ljava/lang/Object;Ljava/lang/Object;Ljava/lang/Object;)I"),
    NATIVE(friendCommand,"(Ljava/lang/String;)Ljava/lang/String;"), NATIVE(worldChange,"()V"), NATIVE(requestStop,"()V"),
    NATIVE(shutdown,"()V"), NATIVE(cleanupPending,"()V")};
#undef NATIVE
}
void bind(JNIEnv* env,jclass bridge,jclass access,Host host) {
    auto& s = runtime(); std::lock_guard lock(s.mutex);
    if (s.bindings.type) throw std::runtime_error("Gameplay already bound");
    auto type = static_cast<jclass>(env->NewGlobalRef(access)); check(env);
    if (!type) throw std::runtime_error("Cannot retain game API class");
    if (env->RegisterNatives(bridge,methods,static_cast<jint>(std::size(methods))) != JNI_OK) {
        env->DeleteGlobalRef(type); check(env); throw std::runtime_error("Cannot bind native gameplay");
    }
    s.bindings.type = type; s.host = std::move(host); s.stopped = true;
}
std::vector<std::u16string> friend_names(JNIEnv* env) {
    return boundary<std::vector<std::u16string>>(env,{},[](Runtime& s,Api& g) {
        s.friends.load(g,s.host);
        std::vector<std::u16string> names;
        names.reserve(s.friends.names.size());
        for (const auto& entry : s.friends.names) names.push_back(entry.first);
        return names;
    });
}
std::pair<bool, std::u16string> next_game(JNIEnv* env) {
    using Reply = std::pair<bool, std::u16string>;
    return boundary<Reply>(env,Reply{false,u"Onyx gameplay is not running."},[](Runtime& s,Api& g) -> Reply {
        try { return s.next.command(g); }
        catch (const JavaError& error) { s.next.pending = false; return {false, u".next failed: " + g.string(g.call("errorText",error.error.get()))}; }
        catch (const std::exception&) { s.next.pending = false; return {false, u".next failed."}; }
    });
}
jobject hud_target(JNIEnv* env, bool aura_enabled, bool preview) {
    auto& s = runtime();
    std::lock_guard lock(s.mutex);
    if (env->ExceptionCheck() || !s.bindings.type) return nullptr;
    Api g{env, s.bindings};
    if (!g.call<bool>("sameThread")) return nullptr;
    const auto projectile=s.host.aimbot?s.host.aimbot():AimbotSnapshot{};
    if(projectile.enabled && projectile.aim && projectile.showInTargetHud
        && s.projectilePreviewValid && s.projectileHasTarget && s.projectileTargetId>=0
        && s.projectileItem>=0 && (projectile.items&(1<<s.projectileItem))
        && s.tracking(g) && s.projectileSampleTick>=g.call<int>("tickCount",s.owner.value)-1
        && !s.scaffold.config.enabled && !s.bedbreaker.owns() && !s.deposit.owns()) {
        if(auto selected=g.call("projectileHudTarget",s.projectileTargetId))return selected;
    }
    if (aura_enabled && s.active(g) && s.target.value) {
        auto target = env->NewLocalRef(s.target.value);
        check(env);
        return target;
    }
    return preview ? g.call("player") : nullptr;
}
void unbind(JNIEnv* env) {
    auto& s = runtime(); std::lock_guard lock(s.mutex);
    if (!s.bindings.type) return;
    Api g{env,s.bindings};
    std::exception_ptr error;
    try { s.shutdown(g); } catch (...) { error = std::current_exception(); }
    env->DeleteGlobalRef(s.bindings.type); s.bindings.type = nullptr;
    s.bindings.methods.clear(); s.host = {};
    if (error) std::rethrow_exception(error);


}
}
