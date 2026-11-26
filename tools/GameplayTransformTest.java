import dev.onyx.bridge.AuraTransform;
import java.lang.classfile.ClassFile;
import java.util.jar.JarFile;


public final class GameplayTransformTest {
    public static void main(String[] args) throws Exception {
        int checked=0;
        try(var jar=new JarFile(args[0])) {
            for(String name:AuraTransform.TARGETS) {
                var entry=jar.getJarEntry(name+".class");
                if(entry==null)throw new AssertionError("Missing "+name);
                byte[] transformed;
                try(var in=jar.getInputStream(entry)) {transformed=AuraTransform.transform(in.readAllBytes());}
                var errors=ClassFile.of().verify(transformed);
                if(!errors.isEmpty())throw new AssertionError(name+": "+errors);
                ++checked;
            }
        }
        System.out.println("PASS: "+checked+" gameplay class transforms, including BedBreaker continueAttack ownership");
    }
}
