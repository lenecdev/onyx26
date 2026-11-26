package dev.onyx.bridge;

import net.minecraft.client.Minecraft;
import net.minecraft.core.Holder;
import net.minecraft.world.effect.MobEffect;
import net.minecraft.world.effect.MobEffects;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.item.Items;
import net.minecraft.world.item.ItemStack;
import com.mojang.blaze3d.vertex.PoseStack;


public final class NoRenderAccess {
    private static long refreshed;
    private static int cached;
    public static final ThreadLocal<Boolean> ownParticles=ThreadLocal.withInitial(()->false);
    private static final java.util.Set<Object> owned=java.util.Collections.newSetFromMap(new java.util.WeakHashMap<>());
    public static void particle(Object particle) {
        if(ownParticles.get())synchronized(owned){owned.add(particle);}
    }
    public static java.util.Queue<?> particles(java.util.Queue<?> stock) {
        if(!hide(16))return stock;
        java.util.ArrayDeque<Object> visible=new java.util.ArrayDeque<>();
        synchronized(owned){for(Object particle:stock)if(owned.contains(particle))visible.add(particle);}
        return visible;
    }
    public static int flags() {
        if(!NativeBridge.enabled)return 0;
        long now=System.nanoTime();
        if(now-refreshed>8_000_000L) {
            var mc=Minecraft.getInstance();
            cached=NativeBridge.onNoRender(mc.player!=null && mc.player.isOnFire() && !mc.player.isSpectator()
                && mc.options.getCameraType().isFirstPerson(),
                mc.player!=null && mc.player.isAlive()?mc.player.hurtTime:0,mc.player!=null?mc.player.getId():-1);
            refreshed=now;
        }
        return cached;
    }
    public static boolean hide(int bit) {return (flags()&bit)!=0;}
    public static float value(float stock,int bit,float replacement) {return hide(bit)?replacement:stock;}
    public static boolean invisible(boolean stock) {return stock && !hide(4);}
    public static boolean effect(LivingEntity entity,Holder<MobEffect> effect) {
        if(effect==MobEffects.BLINDNESS && hide(64) || effect==MobEffects.DARKNESS && hide(128)
            || effect==MobEffects.NAUSEA && hide(256))return false;
        return entity.hasEffect(effect);
    }
    public static float blend(LivingEntity entity,Holder<MobEffect> effect,float partial) {
        if(effect==MobEffects.NAUSEA && hide(256) || effect==MobEffects.DARKNESS && hide(128))return 0;
        return entity.getEffectBlendFactor(effect,partial);
    }
    public static boolean fire(Object pose) {
        int mode=(flags()>>20)&3;
        return mode==1 || mode==3;
    }
    public static Object lowerFire(Object matrix) {

        return ((flags()>>20)&3)==2 ? new org.joml.Matrix4f((org.joml.Matrix4f)matrix).translate(0,-.28f,0) : matrix;
    }
    public static void shield(Object pose,Object held) {
        if(hide(32) && pose instanceof PoseStack stack && held instanceof ItemStack item && item.is(Items.SHIELD))
            stack.translate(0,-.32,0);
    }
    public static boolean texture(Object texture) {
        String id=String.valueOf(texture);
        return id.contains("powder_snow") ? hide(1024) : hide(8192);
    }
}
