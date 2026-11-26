package dev.onyx.bridge;

import java.util.Arrays;
import java.util.HashMap;
import java.util.IdentityHashMap;
import java.util.Iterator;
import java.util.Map;
import net.minecraft.client.Camera;
import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.core.BlockPos;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.resources.Identifier;
import net.minecraft.world.level.block.Block;
import net.minecraft.world.level.block.Blocks;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.level.chunk.EmptyLevelChunk;
import net.minecraft.world.level.chunk.LevelChunk;
import net.minecraft.world.level.chunk.LevelChunkSection;
import net.minecraft.world.level.chunk.status.ChunkStatus;
import net.minecraft.world.phys.AABB;
import net.minecraft.world.phys.Vec3;
import net.minecraft.world.phys.shapes.VoxelShape;
import org.joml.Matrix4f;












public final class BlockFinderAccess {
    private BlockFinderAccess() {}
    public static final int HEADER = BlockEspAccess.HEADER;
    public static final int STRIDE = BlockEspAccess.STRIDE;

    public static final int FOUND = 32;
    private static final int ENTITY_BIT = 0x40000000;
    private static final int MAX_CHUNK_RADIUS = 32;

    private static final long BUDGET_NANOS = 1_000_000L;


    private static final long RESCAN_NEAR_NANOS = 400_000_000L, RESCAN_FAR_NANOS = 2_000_000_000L;


    private static final double RECHECK_RANGE = 24;


    private static final int CHUNK_LIMIT = 1024;



    private static final int CACHED = 11;
    private static final double[] EMPTY = new double[0];

    private static IdentityHashMap<Block, Integer> targets = new IdentityHashMap<>();
    private static int generation;
    private static final HashMap<Long, double[]> chunks = new HashMap<>();
    private static final HashMap<Long, Long> readAt = new HashMap<>();
    private static ClientLevel cachedLevel;
    private static int cachedGeneration = -1;
    private static double[] distances = new double[256];




    public static int setTargets(String[] ids) {
        IdentityHashMap<Block, Integer> next = new IdentityHashMap<>();
        if (ids != null) for (int i = 0; i < ids.length; i++) {
            Block block = block(ids[i]);
            if (block != null) next.putIfAbsent(block, i);
        }
        targets = next;
        generation++;
        return next.size();
    }


    static Block block(String id) {
        if (id == null) return null;
        Identifier key = Identifier.tryParse(id);
        if (key == null || !BuiltInRegistries.BLOCK.containsKey(key)) return null;
        Block block = BuiltInRegistries.BLOCK.getValue(key);
        return block == null || block == Blocks.AIR || block.defaultBlockState().isAir() ? null : block;
    }


    public static int indexOf(Object state) {
        if (!(state instanceof BlockState s)) return -1;
        Integer index = targets.get(s.getBlock());
        return index == null ? -1 : index;
    }




    public static double[] snapshot(double range, int limit, int unused) {
        Minecraft client = Minecraft.getInstance();
        if (client == null || !client.isSameThread()) return null;
        ClientLevel level = client.level;
        if (level == null || !(range > 0) || limit <= 0) return null;
        Camera camera = client.gameRenderer.mainCamera();
        if (camera == null || !camera.isInitialized()) return null;
        if (level != cachedLevel || generation != cachedGeneration) {
            chunks.clear();
            readAt.clear();
            cachedLevel = level;
            cachedGeneration = generation;
        }
        if (targets.isEmpty()) return null;
        if (limit > 8192) limit = 8192;
        Vec3 eye = camera.position();
        float[] cells = camera.getViewRotationProjectionMatrix(new Matrix4f()).get(new float[16]);
        int radius = Math.min(MAX_CHUNK_RADIUS, (int) Math.ceil(range / 16.0));
        int centreX = (int) Math.floor(eye.x) >> 4, centreZ = (int) Math.floor(eye.z) >> 4;
        forgetBeyond(centreX, centreZ, radius + 1);
        read(level, centreX, centreZ, radius);
        return publish(level, eye, cells, range, limit);
    }

    private static long key(int cx, int cz) {
        return ((long) cx << 32) | (cz & 0xFFFFFFFFL);
    }

    private static void forgetBeyond(int centreX, int centreZ, int reach) {
        Iterator<Map.Entry<Long, double[]>> it = chunks.entrySet().iterator();
        while (it.hasNext()) {
            long k = it.next().getKey();
            int cx = (int) (k >> 32), cz = (int) k;
            if (Math.max(Math.abs(cx - centreX), Math.abs(cz - centreZ)) > reach) {
                it.remove();
                readAt.remove(k);
            }
        }
    }



    private static void read(ClientLevel level, int centreX, int centreZ, int radius) {
        long start = System.nanoTime();
        boolean any = false;
        for (int ring = 0; ring <= radius; ring++) {
            long age = ring <= 1 ? RESCAN_NEAR_NANOS : RESCAN_FAR_NANOS;
            for (int dx = -ring; dx <= ring; dx++) {
                for (int dz = -ring; dz <= ring; dz++) {
                    if (Math.max(Math.abs(dx), Math.abs(dz)) != ring) continue;
                    int cx = centreX + dx, cz = centreZ + dz;
                    long k = key(cx, cz);
                    long now = System.nanoTime();
                    Long last = readAt.get(k);
                    if (last != null && now - last < age) continue;
                    if (any && now - start >= BUDGET_NANOS) return;
                    LevelChunk chunk = level.getChunkSource().getChunk(cx, cz, ChunkStatus.FULL, false);
                    if (chunk == null || chunk instanceof EmptyLevelChunk) {
                        chunks.remove(k);
                        readAt.remove(k);
                        continue;
                    }
                    chunks.put(k, scan(level, chunk, cx, cz));
                    readAt.put(k, now);
                    any = true;
                }
            }
        }
    }

    private static double[] scan(ClientLevel level, LevelChunk chunk, int cx, int cz) {
        double[] out = EMPTY;
        int count = 0;
        LevelChunkSection[] sections = chunk.getSections();
        BlockPos.MutableBlockPos pos = new BlockPos.MutableBlockPos();
        for (int i = 0; i < sections.length && count < CHUNK_LIMIT; i++) {
            LevelChunkSection section = sections[i];
            if (section == null || section.hasOnlyAir()) continue;
            if (!section.maybeHas(s -> targets.containsKey(s.getBlock()))) continue;
            int baseY = chunk.getSectionYFromSectionIndex(i) << 4;
            for (int y = 0; y < 16 && count < CHUNK_LIMIT; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
                BlockState state = section.getBlockState(x, y, z);
                Integer index = targets.get(state.getBlock());
                if (index == null) continue;
                pos.set((cx << 4) + x, baseY + y, (cz << 4) + z);
                AABB box = bounds(level, pos, state);
                if ((count + 1) * CACHED > out.length) out = Arrays.copyOf(out, Math.max(16 * CACHED, out.length * 2));
                int at = count++ * CACHED;
                out[at] = box.minX; out[at + 1] = box.minY; out[at + 2] = box.minZ;
                out[at + 3] = box.maxX; out[at + 4] = box.maxY; out[at + 5] = box.maxZ;
                out[at + 6] = index;
                out[at + 7] = id(pos);
                out[at + 8] = pos.getX(); out[at + 9] = pos.getY(); out[at + 10] = pos.getZ();
                if (count >= CHUNK_LIMIT) break;
            }
        }
        return count == 0 ? EMPTY : Arrays.copyOf(out, count * CACHED);
    }

    private static AABB bounds(ClientLevel level, BlockPos pos, BlockState state) {
        VoxelShape shape = state.getShape(level, pos);
        if (shape.isEmpty()) return new AABB(pos);
        return shape.bounds().move(pos);
    }

    private static int id(BlockPos pos) {
        long packed = pos.asLong();
        return (int) (packed ^ (packed >>> 32)) & ~ENTITY_BIT;
    }


    private static double[] publish(ClientLevel level, Vec3 eye, float[] cells, double range, int limit) {
        double furthest = range * range, recheck = RECHECK_RANGE * RECHECK_RANGE;
        int candidates = 0;
        for (double[] boxes : chunks.values()) candidates += boxes.length / CACHED;
        if (distances.length < candidates) distances = new double[Math.max(candidates, distances.length * 2)];
        int inRange = 0;
        for (double[] boxes : chunks.values()) {
            for (int at = 0; at < boxes.length; at += CACHED) {
                double squared = squared(boxes, at, eye);
                if (squared <= furthest) distances[inRange++] = squared;
            }
        }

        double cutoff = furthest;
        if (inRange > limit) {
            double[] sorted = Arrays.copyOf(distances, inRange);
            Arrays.sort(sorted);
            cutoff = sorted[limit - 1];
        }
        double[] out = new double[HEADER + Math.min(limit, inRange) * STRIDE];
        for (int i = 0; i < 16; i++) out[1 + i] = cells[i];
        out[17] = -1;
        BlockPos.MutableBlockPos pos = new BlockPos.MutableBlockPos();
        int count = 0;
        for (double[] boxes : chunks.values()) {
            for (int at = 0; at < boxes.length && count < limit; at += CACHED) {
                double squared = squared(boxes, at, eye);
                if (!(squared <= cutoff)) continue;
                if (squared <= recheck) {
                    pos.set((int) boxes[at + 8], (int) boxes[at + 9], (int) boxes[at + 10]);
                    Integer index = targets.get(level.getBlockState(pos).getBlock());
                    if (index == null || index != (int) boxes[at + 6]) continue;
                }
                int base = HEADER + count * STRIDE;
                out[base] = boxes[at] - eye.x;
                out[base + 1] = boxes[at + 1] - eye.y;
                out[base + 2] = boxes[at + 2] - eye.z;
                out[base + 3] = boxes[at + 3] - boxes[at];
                out[base + 4] = boxes[at + 4] - boxes[at + 1];
                out[base + 5] = boxes[at + 5] - boxes[at + 2];
                out[base + 6] = Math.sqrt(squared);
                out[base + 7] = FOUND;
                out[base + 8] = boxes[at + 7];
                out[base + 9] = boxes[at + 6];
                count++;
            }
        }
        out[0] = count;
        return out;
    }

    private static double squared(double[] boxes, int at, Vec3 eye) {
        double cx = (boxes[at] + boxes[at + 3]) * 0.5 - eye.x;
        double cy = (boxes[at + 1] + boxes[at + 4]) * 0.5 - eye.y;
        double cz = (boxes[at + 2] + boxes[at + 5]) * 0.5 - eye.z;
        return cx * cx + cy * cy + cz * cz;
    }
}
