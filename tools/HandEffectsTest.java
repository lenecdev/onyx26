import dev.onyx.bridge.HandAccess;
import dev.onyx.bridge.NativeBridge;
import dev.onyx.bridge.AuraTransform;
import net.minecraft.client.renderer.SubmitNodeCollector;
import java.lang.classfile.*;
import java.lang.classfile.instruction.InvokeInstruction;

public class HandEffectsTest {
    static void configure(boolean enabled,boolean arm) {
        HandAccess.configure(enabled,0,0,0,0,0,0,1,0,0,0,0,0,0,1,false,1,1,0xB07CFF,null,arm);
    }
    public static void main(String[] args) throws Exception {
        int[] outline={0};
        var collector=(SubmitNodeCollector)java.lang.reflect.Proxy.newProxyInstance(HandEffectsTest.class.getClassLoader(),
            new Class<?>[]{SubmitNodeCollector.class},(proxy,method,values)-> {
                if(method.getName().equals("submitModelPart"))outline[0]=(Integer)values[8];
                return null;
            });
        NativeBridge.enabled=true;
        configure(true,true);

        HandAccess.submitArm(collector,null,null,null,0,0,null);
        if(outline[0]!=0xFFB07CFF)throw new AssertionError("Bare arm missing the configured aura color");
        var asked=HandAccess.class.getDeclaredField("asked");asked.setAccessible(true);
        if(asked.getFloat(null)!=1)throw new AssertionError("Bare hand did not request the effect pass");
        configure(true,false);HandAccess.submitArm(collector,null,null,null,0,0,null);
        if(outline[0]!=0)throw new AssertionError("No-effect arm was outlined");
        configure(false,true);HandAccess.submitArm(collector,null,null,null,0,0,null);
        if(outline[0]!=0)throw new AssertionError("Disabled Hand was outlined");
        configure(true,true);NativeBridge.enabled=false;HandAccess.submitArm(collector,null,null,null,0,0,null);
        if(outline[0]!=0)throw new AssertionError("Unloaded client retained arm outline");
        try(var in=ClassLoader.getSystemResourceAsStream("net/minecraft/client/renderer/entity/player/AvatarRenderer.class")) {
            byte[] changed=AuraTransform.transform(in.readAllBytes());var cf=ClassFile.of();
            if(!cf.verify(changed).isEmpty())throw new AssertionError("Arm transform failed verification");
            int calls=0;
            for(var method:cf.parse(changed).methods())if(method.methodName().equalsString("renderHand"))
                for(var ins:method.code().orElseThrow())if(ins instanceof InvokeInstruction call && call.name().equalsString("submitArm"))calls++;
            if(calls<1)throw new AssertionError("First-person arm rendering is not connected to the hand mask");
        }
        System.out.println("PASS: bare arm effect submission, color, disable/unload and actual renderer transform");
    }
}
