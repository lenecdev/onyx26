package dev.onyx.bridge;

import com.mojang.blaze3d.vertex.PoseStack;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.util.List;
import java.util.Map;
import net.minecraft.client.Camera;
import net.minecraft.client.Minecraft;
import net.minecraft.client.model.geom.ModelPart;
import net.minecraft.client.renderer.entity.LivingEntityRenderer;
import net.minecraft.client.renderer.entity.state.LivingEntityRenderState;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.phys.Vec3;
import org.joml.Matrix4f;
import org.joml.Vector3f;











public final class TargetEspAccess {
    private TargetEspAccess() {}


    public static final int BANDS = 16;






    public static final int LENGTH = 23 + 2 + BANDS;










    public static double[] geometry(Object target) {
        Minecraft client = Minecraft.getInstance();
        if (client == null || !client.isSameThread() || client.level == null) return null;
        Camera camera = client.gameRenderer.mainCamera();
        if (camera == null || !camera.isInitialized()) return null;
        float[] cells = camera.getViewRotationProjectionMatrix(new Matrix4f()).get(new float[16]);
        double[] out = new double[LENGTH];
        for (int i = 0; i < 16; i++) out[7 + i] = cells[i];
        if (!(target instanceof Entity entity) || entity.isRemoved()
                || entity.level() != client.level) return out;
        float partialTick = client.getDeltaTracker().getGameTimeDeltaPartialTick(false);
        Vec3 eye = camera.position();
        Vec3 at = entity.getPosition(partialTick);
        double dx = at.x - eye.x, dy = at.y - eye.y, dz = at.z - eye.z;
        out[0] = 1;
        out[1] = entity.getId();
        out[2] = dx;
        out[3] = dy;
        out[4] = dz;
        out[5] = entity.getBbWidth();
        out[6] = entity.getBbHeight();
        profile(client, entity, partialTick, out, 23);
        return out;
    }

    private static Method scale;
    private static Field children, cubes;
    private static boolean unreadable;












    @SuppressWarnings({"rawtypes", "unchecked"})
    private static void profile(Minecraft client, Entity entity, float partialTick, double[] out, int at) {
        if (unreadable) return;
        try {
            var renderer = client.getEntityRenderDispatcher().getRenderer(entity);
            if (!(renderer instanceof LivingEntityRenderer body)) return;
            if (scale == null) {
                scale = LivingEntityRenderer.class.getDeclaredMethod("scale",
                    LivingEntityRenderState.class, PoseStack.class);
                scale.setAccessible(true);
                children = ModelPart.class.getDeclaredField("children");
                children.setAccessible(true);
                cubes = ModelPart.class.getDeclaredField("cubes");
                cubes.setAccessible(true);
            }

            var state = (LivingEntityRenderState) body.createRenderState();
            body.extractRenderState(entity, state, partialTick);
            var model = body.getModel();
            model.setupAnim(state);
            PoseStack pose = new PoseStack();
            pose.scale(state.scale, state.scale, state.scale);
            pose.scale(-1.0F, -1.0F, 1.0F);
            scale.invoke(body, state, pose);
            pose.translate(0.0F, -1.501F, 0.0F);

            final float[] span = {Float.MAX_VALUE, -Float.MAX_VALUE};
            final java.util.ArrayList<float[]> reach = new java.util.ArrayList<>();
            walk(model.root(), false, pose, reach, span, new Vector3f());
            if (reach.isEmpty() || !(span[1] > span[0])) return;
            final double step = (span[1] - span[0]) / BANDS;
            out[at] = span[0];
            out[at + 1] = span[1];
            for (float[] cube : reach) {

                int from = (int) Math.floor((cube[0] - span[0]) / step);
                int to = (int) Math.ceil((cube[1] - span[0]) / step) - 1;
                from = Math.max(0, Math.min(BANDS - 1, from));
                to = Math.max(from, Math.min(BANDS - 1, to));
                for (int band = from; band <= to; band++)
                    out[at + 2 + band] = Math.max(out[at + 2 + band], cube[2]);
            }
        } catch (Throwable error) {


            unreadable = true;
            for (int i = at; i < at + 2 + BANDS; i++) out[i] = 0;
            NativeBridge.warnOnce("[onyx] Target ESP cannot read models, using hitboxes: ", error);
        }
    }











    private static void walk(ModelPart part, boolean arm, PoseStack pose, List<float[]> reach,
                             float[] span, Vector3f corner) throws IllegalAccessException {
        if (!part.visible) return;
        @SuppressWarnings("unchecked") var own = (List<ModelPart.Cube>) cubes.get(part);
        @SuppressWarnings("unchecked") var below = (Map<String, ModelPart>) children.get(part);
        if (own.isEmpty() && below.isEmpty()) return;
        pose.pushPose();
        part.translateAndRotate(pose);
        if (!part.skipDraw) {
            final Matrix4f matrix = pose.last().pose();
            for (ModelPart.Cube cube : own) {
                float low = Float.MAX_VALUE, high = -Float.MAX_VALUE, out = 0;
                for (int i = 0; i < 8; i++) {
                    matrix.transformPosition((i & 1) != 0 ? cube.maxX / 16.0F : cube.minX / 16.0F,
                                             (i & 2) != 0 ? cube.maxY / 16.0F : cube.minY / 16.0F,
                                             (i & 4) != 0 ? cube.maxZ / 16.0F : cube.minZ / 16.0F, corner);
                    low = Math.min(low, corner.y);
                    high = Math.max(high, corner.y);
                    out = Math.max(out, arm ? Math.abs(corner.x)
                        : (float) Math.sqrt(corner.x * corner.x + corner.z * corner.z));
                }
                reach.add(new float[]{low, high, out});
                span[0] = Math.min(span[0], low);
                span[1] = Math.max(span[1], high);
            }
        }
        for (Map.Entry<String, ModelPart> child : below.entrySet())
            walk(child.getValue(), arm || child.getKey().contains("arm"), pose, reach, span, corner);
        pose.popPose();
    }
}
