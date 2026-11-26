import dev.onyx.bridge.AuraTransform;
import dev.onyx.bridge.GameAccess;
import java.lang.classfile.ClassFile;
import java.lang.classfile.instruction.InvokeInstruction;
import java.lang.reflect.Modifier;
import java.util.HashMap;
import java.util.Map;
import net.minecraft.SharedConstants;
import net.minecraft.server.Bootstrap;
import net.minecraft.world.level.block.Blocks;



public class NoSlowTest {
    static void check(boolean condition, String message) { if (!condition) throw new AssertionError(message); }
    static void expect(String name, Class<?> result, Class<?>... parameters) throws Exception {
        var method = GameAccess.class.getMethod(name, parameters);
        check(Modifier.isStatic(method.getModifiers()) && method.getReturnType() == result, name + " has the wrong shape: " + method);
    }

    static Map<String, Integer> calls(String type, String callee) throws Exception {
        try (var in = ClassLoader.getSystemResourceAsStream(type + ".class")) {
            byte[] changed = AuraTransform.transform(in.readAllBytes());
            var cf = ClassFile.of();
            check(cf.verify(changed).isEmpty(), type + " failed verification");
            Map<String, Integer> out = new HashMap<>();
            for (var method : cf.parse(changed).methods())
                for (var code : method.code().stream().toList())
                    for (var ins : code)
                        if (ins instanceof InvokeInstruction call && call.name().equalsString(callee))
                            out.merge(method.methodName().stringValue(), 1, Integer::sum);
            return out;
        }
    }
    static void only(String type, String callee, String method, int count) throws Exception {
        var found = calls(type, callee);
        check(found.equals(Map.of(method, count)), callee + " in " + type + ": " + found);
    }
    public static void main(String[] args) throws Exception {
        SharedConstants.tryDetectVersion();
        Bootstrap.bootStrap();
        String entity = "net/minecraft/world/entity/Entity", living = "net/minecraft/world/entity/LivingEntity",
            player = "net/minecraft/world/entity/player/Player";
        only(living, "noSlowWater", "travelInWater", 1);
        only(living, "noSlowLava", "travelInLava", 1);
        only(player, "noSlowStuck", "makeStuckInBlock", 1);
        only(player, "noSlowPush", "isPushedByFluid", 1);
        only(player, "noSlowSpeed", "getBlockSpeedFactor", 1);
        only(entity, "noSlowJump", "getBlockJumpFactor", 1);
        only(entity, "noSlowCareful", "isSteppingCarefully", 1);
        check(calls(player, "noSlowBubble").equals(Map.of("onAboveBubbleColumn", 1, "onInsideBubbleColumn", 1)), "bubble column hooks");

        only(player, "edgeFall", "maybeBackOffFromEdge", 3);
        check(calls(player, "canFallAtLeast").get("maybeBackOffFromEdge") == 3, "stock edge checks kept");

        expect("nsStuckKind", int.class, Object.class);
        expect("nsSlowBlock", int.class, Object.class);
        for (String name : new String[] {"nsOnSlime", "nsOnGround"}) expect(name, boolean.class, Object.class);
        expect("nsResetFall", void.class, Object.class);
        expect("nsSpeed", float.class, Object.class);
        check(GameAccess.nsStuckKind(Blocks.COBWEB.defaultBlockState()) == 1, "cobweb");
        check(GameAccess.nsStuckKind(Blocks.SWEET_BERRY_BUSH.defaultBlockState()) == 2, "berry bush");
        check(GameAccess.nsStuckKind(Blocks.POWDER_SNOW.defaultBlockState()) == 3, "powder snow");
        check(GameAccess.nsStuckKind(Blocks.STONE.defaultBlockState()) == 0, "stone");
        System.out.println("PASS: NoSlow and SafeWalk edge hooks in place, block adapters and descriptors");
    }
}
