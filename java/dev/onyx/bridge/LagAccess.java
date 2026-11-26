package dev.onyx.bridge;

import net.minecraft.client.Minecraft;
import net.minecraft.core.component.DataComponents;
import net.minecraft.tags.ItemTags;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.item.BlockItem;
import net.minecraft.world.item.BowItem;
import net.minecraft.world.item.BucketItem;
import net.minecraft.world.item.Items;
import net.minecraft.network.protocol.game.ClientboundBlockUpdatePacket;
import net.minecraft.network.protocol.game.ClientboundEntityEventPacket;
import net.minecraft.network.protocol.game.ClientboundEntityPositionSyncPacket;
import net.minecraft.network.protocol.game.ClientboundLevelParticlesPacket;
import net.minecraft.network.protocol.game.ClientboundMoveEntityPacket;
import net.minecraft.network.protocol.game.ClientboundSectionBlocksUpdatePacket;
import net.minecraft.network.protocol.game.ClientboundSetDisplayObjectivePacket;
import net.minecraft.network.protocol.game.ClientboundSetHealthPacket;
import net.minecraft.network.protocol.game.ClientboundSetObjectivePacket;
import net.minecraft.network.protocol.game.ClientboundSetPlayerTeamPacket;
import net.minecraft.network.protocol.game.ClientboundSetScorePacket;
import net.minecraft.network.protocol.game.ClientboundSoundEntityPacket;
import net.minecraft.network.protocol.game.ClientboundSoundPacket;
import net.minecraft.network.protocol.game.ClientboundSystemChatPacket;
import net.minecraft.network.protocol.game.ClientboundTeleportEntityPacket;



public class LagAccess extends ScaffoldAccess {
    protected LagAccess() {}


    public static boolean lgChat(Object p) { return p instanceof ClientboundSystemChatPacket; }
    public static boolean lgHealth(Object p) { return p instanceof ClientboundSetHealthPacket; }
    public static boolean lgEntityLook(Object p) { return p instanceof ClientboundMoveEntityPacket.Rot; }
    public static boolean lgEntityStatus(Object p) { return p instanceof ClientboundEntityEventPacket; }
    public static boolean lgBlockChange(Object p) { return p instanceof ClientboundBlockUpdatePacket || p instanceof ClientboundSectionBlocksUpdatePacket; }
    public static boolean lgSound(Object p) { return p instanceof ClientboundSoundPacket || p instanceof ClientboundSoundEntityPacket; }
    public static boolean lgParticle(Object p) { return p instanceof ClientboundLevelParticlesPacket; }
    public static boolean lgScoreboard(Object p) {
        return p instanceof ClientboundSetObjectivePacket || p instanceof ClientboundSetScorePacket
            || p instanceof ClientboundSetDisplayObjectivePacket || p instanceof ClientboundSetPlayerTeamPacket;
    }


    public static int lgMoveId(Object p) {
        var level = Minecraft.getInstance().level;
        if (level == null) return -1;
        if (p instanceof ClientboundMoveEntityPacket m) {
            var e = m.getEntity(level);
            return e == null ? -1 : e.getId();
        }
        if (p instanceof ClientboundTeleportEntityPacket t) return t.id();
        if (p instanceof ClientboundEntityPositionSyncPacket s) return s.id();
        return -1;
    }


    public static Object lgMovePos(Object p) {
        if (p instanceof ClientboundMoveEntityPacket.Pos || p instanceof ClientboundMoveEntityPacket.PosRot) {
            var m = (ClientboundMoveEntityPacket)p;
            return new double[]{m.getXa() / 4096.0, m.getYa() / 4096.0, m.getZa() / 4096.0};
        }
        if (p instanceof ClientboundTeleportEntityPacket t && t.relatives().isEmpty()) {
            var pos = t.change().position();
            return new double[]{pos.x, pos.y, pos.z};
        }
        if (p instanceof ClientboundEntityPositionSyncPacket s) {
            var pos = s.values().position();
            return new double[]{pos.x, pos.y, pos.z};
        }
        return null;
    }

    public static boolean lgMoveAbsolute(Object p) {
        return p instanceof ClientboundTeleportEntityPacket || p instanceof ClientboundEntityPositionSyncPacket;
    }


    public static boolean lgSingleplayer() { return Minecraft.getInstance().hasSingleplayerServer(); }
    public static boolean lgOwnScreen() { return Minecraft.getInstance().gui.screen() instanceof MenuScreen; }
    public static boolean lgMayfly(Object player) { return ((Player)player).getAbilities().mayfly; }
    public static boolean lgAdventure(Object player) { return !((Player)player).getAbilities().mayBuild; }
    public static float lgPickRadius(Object e) { return ((Entity)e).getPickRadius(); }


    public static int lgItemKind(Object player) {
        var stack = ((Player)player).getMainHandItem();
        if (stack.isEmpty()) return 0;
        var item = stack.getItem();
        int kind = 0;
        if (stack.is(ItemTags.SWORDS) || stack.is(ItemTags.AXES)) kind |= 1;
        if (item instanceof BlockItem) kind |= 2;
        if (stack.has(DataComponents.CONSUMABLE)) kind |= 4;
        if (item instanceof BucketItem) kind |= 8;
        if (item instanceof BowItem) kind |= 16;
        if (item == Items.FIRE_CHARGE) kind |= 32;
        if (item == Items.FISHING_ROD) kind |= 64;
        if (stack.is(ItemTags.SWORDS)) kind |= 128;
        if (item == Items.LADDER) kind |= 256;
        return kind;
    }
}
