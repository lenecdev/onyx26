import dev.onyx.bridge.GameAccess;
import net.minecraft.SharedConstants;
import net.minecraft.server.Bootstrap;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.network.protocol.game.ServerboundMovePlayerPacket;
import net.minecraft.network.protocol.game.ServerboundPlayerCommandPacket;


public class NoHungerTest {
    static void check(boolean value, String what) { if (!value) throw new AssertionError(what); }
    static void same(ServerboundMovePlayerPacket a, ServerboundMovePlayerPacket b, boolean ground, String what) {
        check(a.getClass() == b.getClass(), what + ": class changed");
        check(b.isOnGround() == ground, what + ": on-ground flag not replaced");
        check(a.hasPosition() == b.hasPosition() && a.hasRotation() == b.hasRotation(), what + ": parts changed");
        check(a.getX(-1) == b.getX(-1) && a.getY(-1) == b.getY(-1) && a.getZ(-1) == b.getZ(-1), what + ": position changed");
        check(a.getYRot(-1) == b.getYRot(-1) && a.getXRot(-1) == b.getXRot(-1), what + ": rotation changed");
        check(a.horizontalCollision() == b.horizontalCollision(), what + ": collision changed");
    }
    public static void main(String[] args) throws Exception {
        SharedConstants.tryDetectVersion(); Bootstrap.bootStrap();
        ServerboundMovePlayerPacket[] packets = {
            new ServerboundMovePlayerPacket.PosRot(1.5, 64.25, -3, 43, -17, true, true),
            new ServerboundMovePlayerPacket.Pos(1.5, 64.25, -3, true, false),
            new ServerboundMovePlayerPacket.Rot(43, -17, true, true),
            new ServerboundMovePlayerPacket.StatusOnly(true, false)};
        for (var packet : packets) {
            String what = packet.getClass().getSimpleName();
            check(GameAccess.movePacket(packet) && GameAccess.nhGround(packet), what + ": ground not read");
            check(GameAccess.nhHasPosition(packet) == packet.hasPosition(), what + ": position presence");
            if (packet.hasPosition()) check(GameAccess.nhY(packet) == 64.25, what + ": height");
            same(packet, (ServerboundMovePlayerPacket) GameAccess.nhWithGround(packet, false), false, what);
            same(packet, (ServerboundMovePlayerPacket) GameAccess.nhWithGround(packet, true), true, what);
        }
        var unsafeClass = Class.forName("sun.misc.Unsafe");
        var singleton = unsafeClass.getDeclaredField("theUnsafe"); singleton.setAccessible(true);
        var player = (LocalPlayer) unsafeClass.getMethod("allocateInstance", Class.class).invoke(singleton.get(null), LocalPlayer.class);
        player.setId(77);
        var start = (ServerboundPlayerCommandPacket) GameAccess.nhSprintCommand(player, true);
        var stop = (ServerboundPlayerCommandPacket) GameAccess.nhSprintCommand(player, false);
        check(start.getAction() == ServerboundPlayerCommandPacket.Action.START_SPRINTING, "start sprint action");
        check(stop.getAction() == ServerboundPlayerCommandPacket.Action.STOP_SPRINTING, "stop sprint action");
        check(start.getId() == player.getId() && stop.getId() == player.getId(), "sprint command entity");
        check(GameAccess.attackTarget(start) == -1 && !GameAccess.movePacket(start), "sprint command misread");
        System.out.println("PASS: NoHunger move packet copies keep every field but on-ground; sprint commands name the player");
    }
}
