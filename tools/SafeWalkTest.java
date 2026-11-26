import dev.onyx.bridge.GameAccess;
import java.lang.reflect.Modifier;



public class SafeWalkTest {
    static void expect(String name, Class<?> result, Class<?>... parameters) throws Exception {
        var method = GameAccess.class.getMethod(name, parameters);
        if (!Modifier.isStatic(method.getModifiers()) || method.getReturnType() != result)
            throw new AssertionError(name + " has the wrong shape: " + method);
    }
    public static void main(String[] args) throws Exception {
        expect("swState", Object.class, Object.class);
        expect("swBoxes", Object.class, Object.class, double.class, double.class, double.class);
        expect("scRawInput", Object.class);
        for (String name : new String[] {"nhGround", "nhHasPosition", "nhExempt", "movePacket", "sprinting"})
            expect(name, boolean.class, Object.class);
        expect("nhY", double.class, Object.class);
        expect("nhWithGround", Object.class, Object.class, boolean.class);
        expect("nhSprintCommand", Object.class, Object.class, boolean.class);
        expect("attackTarget", int.class, Object.class);
        expect("scSendHeld", void.class, Object.class, Object.class, Object.class, boolean.class);
        System.out.println("PASS: SafeWalk and NoHunger adapters match their native descriptors");
    }
}
