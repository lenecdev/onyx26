package dev.onyx.bridge;

import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.client.player.LocalPlayer;
import net.minecraft.client.renderer.state.level.CameraRenderState;
import net.minecraft.client.renderer.state.level.LevelRenderState;
import net.minecraft.client.renderer.state.level.SkyRenderState;
import net.minecraft.sounds.SoundEvent;
import net.minecraft.sounds.SoundEvents;
import net.minecraft.sounds.SoundSource;
import net.minecraft.world.level.dimension.DimensionType;
import net.minecraft.world.level.levelgen.Heightmap;
import net.minecraft.world.level.material.FogType;
import net.minecraft.world.phys.Vec3;
import org.joml.Matrix4f;









public final class WeatherAccess {
    private WeatherAccess() {}


    public static final int FRAME = 48;

    public static final int RAIN = 0, RAIN_ABOVE = 1, THUNDER = 2, IMPACT = 3;



















    public static double[] frame() {
        Minecraft client = Minecraft.getInstance();
        if (client == null || !client.isSameThread()) return null;
        ClientLevel level = client.level;
        if (level == null) return null;
        CameraRenderState camera = client.gameRenderer.gameRenderState().levelRenderState.cameraRenderState;
        if (camera == null || !camera.initialized || camera.isPanoramicMode) return null;
        if (camera.projectionMatrix == null || camera.viewRotationMatrix == null || camera.pos == null) return null;
        double[] out = new double[FRAME];
        float[] cells = new Matrix4f(camera.projectionMatrix).mul(camera.viewRotationMatrix).get(new float[16]);
        for (int i = 0; i < 16; i++) out[i] = cells[i];
        Vec3 eye = camera.pos;
        out[16] = eye.x; out[17] = eye.y; out[18] = eye.z;
        LocalPlayer player = client.player;
        if (player != null) {
            out[19] = player.getX(); out[20] = player.getY(); out[21] = player.getZ();
            out[22] = player.onGround() ? 1 : 0;
        } else {
            out[19] = eye.x; out[20] = eye.y; out[21] = eye.z;
        }
        out[23] = System.identityHashCode(level);
        out[24] = camera.fogType != null && camera.fogType != FogType.NONE ? 1 : 0;
        if (camera.fogData != null && camera.fogData.color != null) {
            out[25] = camera.fogData.color.x; out[26] = camera.fogData.color.y; out[27] = camera.fogData.color.z;
        } else {
            out[25] = 0.7; out[26] = 0.8; out[27] = 1.0;
        }
        out[28] = camera.projectionMatrix.m00();
        out[29] = camera.projectionMatrix.m11();
        LevelRenderState state = client.gameRenderer.gameRenderState().levelRenderState;
        SkyRenderState sky = state.skyRenderState;
        if (sky != null) {


            double angle = sky.sunAngle;
            out[30] = -Math.sin(angle); out[31] = Math.cos(angle); out[32] = 0;
            out[33] = sky.skybox == DimensionType.Skybox.OVERWORLD ? 1
                : sky.skybox == DimensionType.Skybox.END ? 2 : 0;
            out[34] = sky.rainBrightness;
            int glow = sky.sunriseAndSunsetColor;
            out[36] = ((glow >> 16) & 0xFF) / 255.0; out[37] = ((glow >> 8) & 0xFF) / 255.0;
            out[38] = (glow & 0xFF) / 255.0; out[39] = ((glow >>> 24) & 0xFF) / 255.0;

            int overhead = sky.skyColor;
            out[44] = ((overhead >> 16) & 0xFF) / 255.0; out[45] = ((overhead >> 8) & 0xFF) / 255.0;
            out[46] = (overhead & 0xFF) / 255.0;
        } else {
            out[31] = 1; out[34] = 1;
            out[44] = 0.47; out[45] = 0.65; out[46] = 1.0;
        }

        out[47] = Float.isFinite(camera.hudFov) && camera.hudFov > 1f ? camera.hudFov : 70.0;
        if (state.weatherRenderState != null) out[35] = state.weatherRenderState.intensity;
        if (player != null) {
            Vec3 at = player.getPosition(client.getDeltaTracker().getGameTimeDeltaPartialTick(true));
            out[40] = at.x - eye.x;
            out[41] = at.y + player.getEyeHeight() * 0.7 - eye.y;
            out[42] = at.z - eye.z;
        } else {
            out[41] = -0.5;
        }
        out[43] = client.gameRenderer.mainCamera() != null
            && client.gameRenderer.mainCamera().isDetached() ? 1 : 0;
        return out;
    }








    public static boolean heights(int x0, int z0, int size, int row, int rows, int[] out) {
        Minecraft client = Minecraft.getInstance();
        if (client == null) return false;
        ClientLevel level = client.level;
        if (level == null || out == null || out.length < size * rows) return false;
        for (int r = 0; r < rows; r++)
            for (int x = 0; x < size; x++) {
                int wx=x0+x,wz=z0+row+r;
                int height=level.getHeight(Heightmap.Types.MOTION_BLOCKING,wx,wz);
                boolean fluid=!level.getFluidState(new net.minecraft.core.BlockPos(wx,height-1,wz)).isEmpty();

                out[r*size+x]=height*2+(fluid?1:0);
            }
        return true;
    }






    public static long alContext() { return GameAccess.alContext(); }
    public static int alBuffer(short[] pcm, int rate) { return GameAccess.alBuffer(pcm, rate); }
    public static int alSource() { return GameAccess.alSource(); }
    public static boolean alOwned(int source) { return GameAccess.alOwned(source); }

    public static void alLoop(int source, int buffer) {
        org.lwjgl.openal.AL10.alSourceStop(source);
        org.lwjgl.openal.AL10.alSourcei(source, org.lwjgl.openal.AL10.AL_BUFFER, buffer);
        org.lwjgl.openal.AL10.alSourcei(source, org.lwjgl.openal.AL10.AL_LOOPING, org.lwjgl.openal.AL10.AL_TRUE);
        org.lwjgl.openal.AL10.alSourcef(source, org.lwjgl.openal.AL10.AL_GAIN, 0);
        org.lwjgl.openal.AL10.alSourcePlay(source);
    }
    public static void alGain(int source, float gain, float pitch) {
        org.lwjgl.openal.AL10.alSourcef(source, org.lwjgl.openal.AL10.AL_GAIN, gain);
        org.lwjgl.openal.AL10.alSourcef(source, org.lwjgl.openal.AL10.AL_PITCH, pitch);
    }
    public static void alHalt(int source) { org.lwjgl.openal.AL10.alSourceStop(source); }
    public static void alRelease(int source, int buffer) {
        if (source != 0) GameAccess.alDeleteSource(source);
        if (buffer != 0) GameAccess.alDeleteBuffer(buffer);
    }

    public static float volume() {
        return Minecraft.getInstance().options.getFinalSoundSourceVolume(SoundSource.WEATHER);
    }


    public static void play(int sound, double x, double y, double z, float volume, float pitch) {
        Minecraft client = Minecraft.getInstance();
        if (client == null || client.level == null) return;
        SoundEvent event = switch (sound) {
            case RAIN -> SoundEvents.WEATHER_RAIN;
            case RAIN_ABOVE -> SoundEvents.WEATHER_RAIN_ABOVE;
            case THUNDER -> SoundEvents.LIGHTNING_BOLT_THUNDER;
            case IMPACT -> SoundEvents.LIGHTNING_BOLT_IMPACT;
            default -> null;
        };
        if (event == null) return;
        client.level.playLocalSound(x, y, z, event, SoundSource.WEATHER, volume, pitch, false);
    }
}
