package dev.onyx.bridge;

import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import net.minecraft.client.Camera;
import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.core.BlockPos;
import net.minecraft.core.Direction;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.world.item.DyeColor;
import net.minecraft.world.level.block.BedBlock;
import net.minecraft.world.level.block.Block;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.level.block.state.properties.BedPart;
import net.minecraft.world.level.chunk.EmptyLevelChunk;
import net.minecraft.world.level.chunk.LevelChunk;
import net.minecraft.world.level.chunk.LevelChunkSection;
import net.minecraft.world.level.chunk.status.ChunkStatus;
import net.minecraft.world.phys.Vec3;
import org.joml.Matrix4f;






public final class BedPlatesAccess {
    private BedPlatesAccess() {}

    public static final int HEADER = 17;

    public static final int ROWS = 5;


    public static final int STRIDE = 9 + ROWS * 2;


    private static final double LIFT = 9.0 / 16.0;
    private static final int MAX_CHUNK_RADIUS = 32;
    private static final int ENTITY_BIT = 0x40000000;


    private static final Direction[] FACES = {Direction.DOWN, Direction.UP, Direction.NORTH,
        Direction.SOUTH, Direction.WEST, Direction.EAST};




    private static final int CACHED = 8 + ROWS * 2;
    private static double[] cache = new double[0];
    private static int cacheCount;
    private static ClientLevel cachedLevel;
    private static long cachedAt;
    private static int cachedKey;
    private static int cachedChunkX, cachedChunkZ;





    public static double[] snapshot(double range, int radius, boolean own, boolean enemy,
                                    boolean anywhere, int refreshMs) {
        Minecraft client = Minecraft.getInstance();
        if (client == null || !client.isSameThread()) return null;
        ClientLevel level = client.level;
        if (level == null || !(range > 0)) return null;
        Camera camera = client.gameRenderer.mainCamera();
        if (camera == null || !camera.isInitialized()) return null;
        radius = Math.max(1, Math.min(6, radius));
        Vec3 eye = camera.position();
        float[] cells = camera.getViewRotationProjectionMatrix(new Matrix4f()).get(new float[16]);

        int chunks = Math.min(MAX_CHUNK_RADIUS, (int) Math.ceil(range / 16.0));
        int chunkX = (int) Math.floor(eye.x) >> 4, chunkZ = (int) Math.floor(eye.z) >> 4;
        int key = chunks << 8 | radius << 3 | (own ? 4 : 0) | (enemy ? 2 : 0) | (anywhere ? 1 : 0);
        long now = System.nanoTime();
        long period = Math.max(50, refreshMs) * 1_000_000L;
        if (level != cachedLevel || key != cachedKey || chunkX != cachedChunkX
                || chunkZ != cachedChunkZ || now - cachedAt >= period) {
            cacheCount = 0;
            if (anywhere || BlockEspAccess.bedwars(client, level)) {
                int ownColour = BlockEspAccess.ownBedColor(client);
                scan(level, chunkX, chunkZ, chunks, radius, own, enemy, ownColour);
            }
            cachedLevel = level;
            cachedKey = key;
            cachedChunkX = chunkX;
            cachedChunkZ = chunkZ;
            cachedAt = now;
        }

        double furthest = range * range;
        double[] out = new double[HEADER + cacheCount * STRIDE];
        for (int i = 0; i < 16; i++) out[1 + i] = cells[i];
        int count = 0;
        for (int i = 0; i < cacheCount; i++) {
            int at = i * CACHED;
            double hx = cache[at], hy = cache[at + 1], hz = cache[at + 2];
            double dx = hx + 0.5 - eye.x, dy = hy + 0.5 - eye.y, dz = hz + 0.5 - eye.z;
            double squared = dx * dx + dy * dy + dz * dz;
            if (!(squared <= furthest)) continue;
            int base = HEADER + count++ * STRIDE;
            out[base] = hx + 0.5 - eye.x;
            out[base + 1] = hy + LIFT - eye.y;
            out[base + 2] = hz + 0.5 - eye.z;
            out[base + 3] = Math.sqrt(squared);
            System.arraycopy(cache, at + 3, out, base + 4, CACHED - 3);
        }
        out[0] = count;
        return out;
    }

    private static void scan(ClientLevel level, int centreX, int centreZ, int chunks, int radius,
                             boolean own, boolean enemy, int ownColour) {
        for (int cx = centreX - chunks; cx <= centreX + chunks; cx++) {
            for (int cz = centreZ - chunks; cz <= centreZ + chunks; cz++) {
                LevelChunk chunk = level.getChunkSource().getChunk(cx, cz, ChunkStatus.FULL, false);
                if (chunk == null || chunk instanceof EmptyLevelChunk) continue;
                beds(level, chunk, cx, cz, radius, own, enemy, ownColour);
            }
        }
    }



    private static void beds(ClientLevel level, LevelChunk chunk, int cx, int cz, int radius,
                             boolean own, boolean enemy, int ownColour) {
        LevelChunkSection[] sections = chunk.getSections();
        for (int i = 0; i < sections.length; i++) {
            LevelChunkSection section = sections[i];
            if (section == null || section.hasOnlyAir()) continue;
            if (!section.maybeHas(s -> s.getBlock() instanceof BedBlock)) continue;
            int baseY = chunk.getSectionYFromSectionIndex(i) << 4;
            for (int y = 0; y < 16; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
                BlockState state = section.getBlockState(x, y, z);
                if (!(state.getBlock() instanceof BedBlock bed)) continue;
                if (state.getValue(BedBlock.PART) != BedPart.HEAD) continue;
                DyeColor colour = bed.getColor();
                boolean mine = ownColour >= 0 && colour != null && colour.getId() == ownColour;
                if (mine ? !own : !enemy) continue;
                BlockPos head = new BlockPos((cx << 4) + x, baseY + y, (cz << 4) + z);
                BlockPos foot = head.relative(state.getValue(BedBlock.FACING).getOpposite());
                defend(level, head, foot, radius, mine);
            }
        }
    }




    private static void defend(ClientLevel level, BlockPos head, BlockPos foot, int radius, boolean mine) {
        int minX = Math.min(head.getX(), foot.getX()) - radius;
        int maxX = Math.max(head.getX(), foot.getX()) + radius;
        int minZ = Math.min(head.getZ(), foot.getZ()) - radius;
        int maxZ = Math.max(head.getZ(), foot.getZ()) + radius;
        int minY = head.getY();
        int maxY = Math.min(level.getMaxY(), head.getY() + radius);



        Map<Integer, int[]> tally = new LinkedHashMap<>();
        int total = 0;
        HashSet<Long> visited = new HashSet<>();
        ArrayDeque<BlockPos> queue = new ArrayDeque<>();
        visited.add(head.asLong());
        visited.add(foot.asLong());
        for (BlockPos half : new BlockPos[] {head, foot})
            for (Direction face : FACES) {
                BlockPos next = half.relative(face);
                if (next.getY() >= minY) queue.add(next);
            }

        while (!queue.isEmpty()) {
            BlockPos pos = queue.poll();
            if (pos.getY() < minY || pos.getY() > maxY) continue;
            if (pos.getX() < minX || pos.getX() > maxX) continue;
            if (pos.getZ() < minZ || pos.getZ() > maxZ) continue;
            if (!visited.add(pos.asLong())) continue;
            BlockState found = level.getBlockState(pos);
            if (!defends(found)) continue;
            Block block = found.getBlock();
            int item = BuiltInRegistries.ITEM.getId(block.asItem());
            tally.computeIfAbsent(item, k -> new int[1])[0]++;
            total++;
            for (Direction face : FACES) queue.add(pos.relative(face));
        }
        if (total == 0) return;

        List<int[]> rows = new ArrayList<>(tally.size());
        for (Map.Entry<Integer, int[]> entry : tally.entrySet())
            rows.add(new int[] {entry.getKey(), entry.getValue()[0]});

        rows.sort((a, b) -> Integer.compare(b[1], a[1]));

        if ((cacheCount + 1) * CACHED > cache.length)
            cache = java.util.Arrays.copyOf(cache, Math.max(16 * CACHED, cache.length * 2));
        int at = cacheCount++ * CACHED;
        int shown = Math.min(ROWS, rows.size());
        cache[at] = head.getX();
        cache[at + 1] = head.getY();
        cache[at + 2] = head.getZ();
        cache[at + 3] = id(head);
        cache[at + 4] = mine ? 1 : 0;
        cache[at + 5] = total;
        cache[at + 6] = shown;
        cache[at + 7] = rows.size() - shown;
        for (int i = 0; i < ROWS; i++) {
            cache[at + 8 + i * 2] = i < shown ? rows.get(i)[0] : 0;
            cache[at + 9 + i * 2] = i < shown ? rows.get(i)[1] : 0;
        }
    }





    private static boolean defends(BlockState state) {
        if (state.isAir()) return false;
        Block block = state.getBlock();
        if (block instanceof BedBlock) return false;
        return state.isSolid() || block == Blocks.COBWEB;
    }

    private static int id(BlockPos pos) {
        long packed = pos.asLong();
        return (int) (packed ^ (packed >>> 32)) & ~ENTITY_BIT;
    }
}
