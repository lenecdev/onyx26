package dev.onyx.bridge;

import java.lang.reflect.Field;
import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.components.PlayerTabOverlay;
import net.minecraft.network.chat.Component;
import net.minecraft.network.protocol.game.ServerboundMovePlayerPacket;
import net.minecraft.world.entity.Entity;


public class StasisAccess extends PacketLogAccess {
    protected StasisAccess() {}
    private static Field header;
    public static boolean stasisSingleplayer() {return Minecraft.getInstance().isLocalServer();}
    public static void stasisVelocity(Object raw,double x,double y,double z) {
        ((Entity)raw).setDeltaMovement(x,y,z);
    }
    public static boolean stasisLookOnly(Object packet) {
        return packet instanceof ServerboundMovePlayerPacket.Rot;
    }
    public static Object stasisLook(Object raw) {
        Entity p=(Entity)raw;
        return new ServerboundMovePlayerPacket.Rot(p.getYRot(),p.getXRot(),p.onGround(),p.horizontalCollision);
    }
    public static Object stasisTabHeader() {
        try {
            var client=Minecraft.getInstance();
            if(client.gui==null || client.gui.hud==null)return "";
            if(header==null) {header=PlayerTabOverlay.class.getDeclaredField("header");header.setAccessible(true);}
            Component text=(Component)header.get(client.gui.hud.getTabList());
            return text==null?"":text.getString();
        } catch(ReflectiveOperationException error) {return "";}
    }
}
