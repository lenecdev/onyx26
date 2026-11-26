import dev.onyx.bridge.NativeBridge;
import dev.onyx.bridge.NoRenderAccess;
import java.lang.classfile.*;
import java.lang.classfile.instruction.InvokeInstruction;
import java.util.*;

public class NoRenderTest {
    static void check(String type,String... required) throws Exception {
        byte[] source;
        try(var stream=ClassLoader.getSystemResourceAsStream(type.replace('.','/')+".class")) {
            if(stream==null)throw new AssertionError(type);
            source=stream.readAllBytes();
        }
        byte[] changed=NativeBridge.transform(source);
        var cf=ClassFile.of(ClassFile.ClassHierarchyResolverOption.of(ClassHierarchyResolver.ofResourceParsing(ClassLoader.getSystemClassLoader())));
        var errors=cf.verify(changed);
        if(!errors.isEmpty())throw new AssertionError(type+": "+errors);
        Set<String> callbacks=new HashSet<>();
        for(var m:cf.parse(changed).methods())for(var code:m.code().stream().toList())for(var ins:code)
            if(ins instanceof InvokeInstruction call && call.owner().asInternalName().equals("dev/onyx/bridge/NoRenderAccess"))
                callbacks.add(call.name().stringValue());
        for(String name:required)if(!callbacks.contains(name))throw new AssertionError(type+" missing "+name);
    }
    public static void main(String[] args) throws Exception {
        check("net.minecraft.client.renderer.GameRenderer","hide","blend","value");
        check("net.minecraft.client.Camera","hide","effect","value");
        check("net.minecraft.client.renderer.ScreenEffectRenderer","fire","lowerFire","hide");
        check("net.minecraft.client.renderer.Lightmap","value");
        check("net.minecraft.client.gui.Hud","hide","texture","value");
        check("net.minecraft.client.renderer.entity.LivingEntityRenderer","invisible");
        check("net.minecraft.client.renderer.ItemInHandRenderer");
        check("net.minecraft.client.multiplayer.ClientPacketListener","hide");
        check("net.minecraft.client.renderer.fog.environment.MobEffectFogEnvironment","effect");
        check("net.minecraft.client.particle.ParticleEngine","particle");
        for(String name:List.of("QuadParticleGroup","ItemPickupParticleGroup","ElderGuardianParticleGroup"))
            check("net.minecraft.client.particle."+name,"particles");
        if(NoRenderAccess.hide(-1) || !NoRenderAccess.invisible(true))throw new AssertionError("Disabled bridge changes visuals");

        var flags=NoRenderAccess.class.getDeclaredField("cached");flags.setAccessible(true);
        var time=NoRenderAccess.class.getDeclaredField("refreshed");time.setAccessible(true);
        NativeBridge.enabled=true;flags.setInt(null,16|4);time.setLong(null,System.nanoTime()+1_000_000_000L);
        Object own=new Object(),vanilla=new Object();
        NoRenderAccess.ownParticles.set(true);NoRenderAccess.particle(own);NoRenderAccess.ownParticles.set(false);
        var queue=new ArrayDeque<Object>();queue.add(own);queue.add(vanilla);
        var filtered=NoRenderAccess.particles(queue);
        if(filtered.size()!=1 || filtered.peek()!=own || queue.size()!=2)throw new AssertionError("Own particle preservation");
        if(NoRenderAccess.invisible(true))throw new AssertionError("Invisibility suppression");


        var cf=ClassFile.of();
        var fixture=java.lang.constant.ClassDesc.of("NoRenderFovFixture");
        byte[] original=cf.build(fixture,b-> {
            b.withMethodBody("<init>",java.lang.constant.MethodTypeDesc.ofDescriptor("()V"),ClassFile.ACC_PUBLIC,
                c->c.aload(0).invokespecial(java.lang.constant.ConstantDescs.CD_Object,"<init>",java.lang.constant.MethodTypeDesc.ofDescriptor("()V")).return_());
            b.withMethodBody("modifyFovBasedOnDeathOrFluid",java.lang.constant.MethodTypeDesc.ofDescriptor("(FF)F"),ClassFile.ACC_PUBLIC,
                c->c.fload(2).loadConstant(.8f).fmul().freturn());
        });
        var transform=NativeBridge.class.getDeclaredMethod("noRenderTransform",ClassFile.class,ClassModel.class,String.class);
        transform.setAccessible(true);
        byte[] patched=(byte[])transform.invoke(null,cf,cf.parse(original),"net/minecraft/client/Camera");
        class Loader extends ClassLoader {Class<?> load(byte[] bytes){return defineClass(null,bytes,0,bytes.length);}}
        Class<?> type=new Loader().load(patched);
        Object camera=type.getConstructor().newInstance();
        var fov=type.getMethod("modifyFovBasedOnDeathOrFluid",float.class,float.class);
        flags.setInt(null,2);time.setLong(null,System.nanoTime()+1_000_000_000L);
        for(float partial:new float[]{0,.5f,1})for(float angle:new float[]{15,70,110})
            if((float)fov.invoke(camera,partial,angle)!=angle)throw new AssertionError("FOV angle replaced by partial tick");
        flags.setInt(null,2<<20);
        var matrix=new org.joml.Matrix4f().translate(.24f,-.3f,0).rotateY(-.17453292f);
        var originalMatrix=new org.joml.Matrix4f(matrix);
        var lowered=(org.joml.Matrix4f)NoRenderAccess.lowerFire(matrix);
        if(!matrix.equals(originalMatrix))throw new AssertionError("Lower fire mutates shared matrix");
        var beforeBottom=matrix.transformPosition(new org.joml.Vector3f(0,-.5f,-.5f));
        var beforeTop=matrix.transformPosition(new org.joml.Vector3f(0,.5f,-.5f));
        var afterBottom=lowered.transformPosition(new org.joml.Vector3f(0,-.5f,-.5f));
        var afterTop=lowered.transformPosition(new org.joml.Vector3f(0,.5f,-.5f));
        if(Math.abs(beforeBottom.distance(beforeTop)-afterBottom.distance(afterTop))>.00001f)
            throw new AssertionError("Lower fire must not scale the sprite");
        if(afterTop.y>=beforeTop.y || Math.abs((afterTop.y-beforeTop.y)+.28f)>.00001f)
            throw new AssertionError("Lower fire must translate downward");

        var projection=new org.joml.Matrix4f().perspective((float)Math.toRadians(70),16f/9f,.05f,100);
        for(float x:new float[]{-.5f,.5f}) {
            var tip=projection.transformProject(lowered.transformPosition(new org.joml.Vector3f(x,.5f,-.5f)));
            if(tip.y<=-1 || tip.y>=0)throw new AssertionError("Lower fire tip must remain in bottom half of viewport: "+tip);
        }
        NativeBridge.enabled=false;
        if(NoRenderAccess.lowerFire(matrix)!=matrix)throw new AssertionError("Disable must restore fire matrix");
        if(Math.abs((float)fov.invoke(camera,.5f,70f)-56f)>.001)throw new AssertionError("Disable must restore vanilla FOV");
        NativeBridge.enabled=false;
        if(NoRenderAccess.particles(queue)!=queue)throw new AssertionError("Disable restores vanilla particles");
        System.out.println("PASS: NoRender transformer verification, hooks, disable and own-particle preservation");
    }
}
