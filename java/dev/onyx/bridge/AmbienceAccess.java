package dev.onyx.bridge;

import net.minecraft.client.Minecraft;
import net.minecraft.client.renderer.BiomeColors;
import net.minecraft.client.renderer.state.LightmapRenderState;
import net.minecraft.core.BlockPos;
import net.minecraft.world.level.ColorResolver;
import net.minecraft.world.level.Level;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.level.block.state.BlockState;
import org.joml.Vector3f;











public final class AmbienceAccess {
    private AmbienceAccess() {}






    private static volatile boolean clear;











    public static void apply(LightmapRenderState state) {
        try {


            int flags = NativeBridge.onAmbienceFrame();
            clear = (flags & 2) != 0;
            if ((flags & 1) != 0) rebuildWorld();
            if (state == null || !state.needsUpdate) return;
            if (state.skyLightColor == null || state.ambientColor == null) return;


            float[] values = {
                state.skyLightColor.x(), state.skyLightColor.y(), state.skyLightColor.z(),
                state.skyFactor,
                state.ambientColor.x(), state.ambientColor.y(), state.ambientColor.z(),
                state.brightness, state.darknessEffectScale};
            if (!NativeBridge.onAmbience(values)) return;
            state.skyLightColor = new Vector3f(values[0], values[1], values[2]);
            state.skyFactor = values[3];
            state.ambientColor = new Vector3f(values[4], values[5], values[6]);
            state.brightness = values[7];
            state.darknessEffectScale = values[8];
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Ambience lighting unavailable: ", error);
        }
    }



















    private static void rebuildWorld() {
        Minecraft client = Minecraft.getInstance();
        if (client == null) return;
        client.execute(() -> {
            try {
                if (client.level == null || client.levelExtractor == null) return;
                client.levelExtractor.allChanged();
            } catch (Throwable error) {
                NativeBridge.warnOnce("[onyx] Ambience world rebuild failed: ", error);
            }
        });
    }











    public static int tint(int stock, ColorResolver resolver, BlockPos pos) {
        try {
            int kind = resolver == BiomeColors.GRASS_COLOR_RESOLVER ? 0
                     : resolver == BiomeColors.FOLIAGE_COLOR_RESOLVER ? 1
                     : resolver == BiomeColors.DRY_FOLIAGE_COLOR_RESOLVER ? 2
                     : resolver == BiomeColors.WATER_COLOR_RESOLVER ? 3 : -1;

            if (kind < 0 || pos == null) return stock;
            return NativeBridge.onAmbienceTint(stock, kind, pos.getX(), pos.getY(), pos.getZ());
        } catch (Throwable error) {
            return stock;
        }
    }











    public static int leafTint(int stock, BlockState state, BlockPos pos) {
        try {
            if (state == null || pos == null) return stock;
            if (state.is(Blocks.BIRCH_LEAVES) || state.is(Blocks.SPRUCE_LEAVES))
                return NativeBridge.onAmbienceTint(stock, 1, pos.getX(), pos.getY(), pos.getZ());
            return stock;
        } catch (Throwable error) {
            return stock;
        }
    }












    public static float rain(float stock, Level level) {
        try {
            return clear && level != null && level.isClientSide() ? 0 : stock;
        } catch (Throwable error) {
            return stock;
        }
    }


    public static boolean keepSky() {
        return clear;
    }








    public static long clockTime(long stock) {
        try {
            return NativeBridge.onAmbienceTime(stock);
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Ambience clock unavailable: ", error);
            return stock;
        }
    }
}
