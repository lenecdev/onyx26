package dev.onyx.bridge;

import java.util.Collection;
import java.util.Locale;
import java.util.Optional;
import java.util.regex.Pattern;
import net.minecraft.client.Camera;
import net.minecraft.client.Minecraft;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.client.multiplayer.ServerData;
import net.minecraft.core.BlockPos;
import net.minecraft.core.Direction;
import net.minecraft.network.chat.Component;
import net.minecraft.network.chat.TextColor;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.entity.vehicle.boat.AbstractChestBoat;
import net.minecraft.world.entity.vehicle.minecart.MinecartChest;
import net.minecraft.world.entity.vehicle.minecart.MinecartHopper;
import net.minecraft.world.item.DyeColor;
import net.minecraft.world.level.block.BedBlock;
import net.minecraft.world.level.block.Block;
import net.minecraft.world.level.block.ChestBlock;
import net.minecraft.world.level.block.CopperChestBlock;
import net.minecraft.world.level.block.entity.AbstractFurnaceBlockEntity;
import net.minecraft.world.level.block.entity.BarrelBlockEntity;
import net.minecraft.world.level.block.entity.BlockEntity;
import net.minecraft.world.level.block.entity.BrewingStandBlockEntity;
import net.minecraft.world.level.block.entity.ChestBlockEntity;
import net.minecraft.world.level.block.entity.CrafterBlockEntity;
import net.minecraft.world.level.block.entity.DecoratedPotBlockEntity;
import net.minecraft.world.level.block.entity.DispenserBlockEntity;
import net.minecraft.world.level.block.entity.EnderChestBlockEntity;
import net.minecraft.world.level.block.entity.HopperBlockEntity;
import net.minecraft.world.level.block.entity.ShelfBlockEntity;
import net.minecraft.world.level.block.entity.ShulkerBoxBlockEntity;
import net.minecraft.world.level.block.entity.TrappedChestBlockEntity;
import net.minecraft.world.level.block.state.BlockState;
import net.minecraft.world.level.block.state.properties.BedPart;
import net.minecraft.world.level.block.state.properties.ChestType;
import net.minecraft.world.level.chunk.EmptyLevelChunk;
import net.minecraft.world.level.chunk.LevelChunk;
import net.minecraft.world.level.chunk.LevelChunkSection;
import net.minecraft.world.level.chunk.status.ChunkStatus;
import net.minecraft.world.phys.AABB;
import net.minecraft.world.phys.Vec3;
import net.minecraft.world.phys.shapes.VoxelShape;
import net.minecraft.world.scores.DisplaySlot;
import net.minecraft.world.scores.Objective;
import net.minecraft.world.scores.PlayerScoreEntry;
import net.minecraft.world.scores.PlayerTeam;
import net.minecraft.world.scores.Scoreboard;
import net.minecraft.world.scores.TeamColor;
import org.joml.Matrix4f;







public final class BlockEspAccess {
    private BlockEspAccess() {}


    public static final int HEADER = 18;


    public static final int STRIDE = 10;

    public static final int CHEST = 0, TRAPPED_CHEST = 1, COPPER_CHEST = 2, ENDER_CHEST = 3,
        SHULKER_BOX = 4, BARREL = 5, HOPPER = 6, DISPENSER = 7, FURNACE = 8, BREWING_STAND = 9,
        CRAFTER = 10, DECORATED_POT = 11, SHELF = 12, CHEST_MINECART = 13, HOPPER_MINECART = 14,
        CHEST_BOAT = 15, BED = 16;

    public static final int BEDS_ANYWHERE = 1 << 17;


    private static final int ENTITY_BIT = 0x40000000;



    private static final long RESCAN_NANOS = 250_000_000L;


    private static final int MAX_CHUNK_RADIUS = 32;
    private static final double BED_HEIGHT = 0.5625;




    private static final int CACHED = 9;
    private static double[] cache = new double[0];
    private static int cacheCount;
    private static ClientLevel cachedLevel;
    private static long cachedAt;
    private static int cachedMask;
    private static int cachedRadius;
    private static int cachedChunkX, cachedChunkZ;
    private static boolean cachedBeds;
    private static int cachedOwnBed = -1;




    public static double[] snapshot(double range, int limit, int kindMask) {
        Minecraft client = Minecraft.getInstance();
        if (client == null || !client.isSameThread()) return null;
        ClientLevel level = client.level;
        if (level == null || !(range > 0) || limit <= 0) return null;
        Camera camera = client.gameRenderer.mainCamera();
        if (camera == null || !camera.isInitialized()) return null;
        if (limit > 8192) limit = 8192;
        float partialTick = client.getDeltaTracker().getGameTimeDeltaPartialTick(false);
        Vec3 eye = camera.position();
        float[] cells = camera.getViewRotationProjectionMatrix(new Matrix4f()).get(new float[16]);

        int radius = Math.min(MAX_CHUNK_RADIUS, (int) Math.ceil(range / 16.0));
        int chunkX = (int) Math.floor(eye.x) >> 4, chunkZ = (int) Math.floor(eye.z) >> 4;
        long now = System.nanoTime();
        if (level != cachedLevel || kindMask != cachedMask || radius != cachedRadius
                || chunkX != cachedChunkX || chunkZ != cachedChunkZ || now - cachedAt >= RESCAN_NANOS) {
            cachedBeds = (kindMask & (1 << BED)) != 0
                && ((kindMask & BEDS_ANYWHERE) != 0 || bedwars(client, level));
            cachedOwnBed = cachedBeds ? ownBedColor(client) : -1;
            cacheCount = 0;
            scan(level, chunkX, chunkZ, radius, kindMask, cachedBeds);
            cachedLevel = level;
            cachedMask = kindMask;
            cachedRadius = radius;
            cachedChunkX = chunkX;
            cachedChunkZ = chunkZ;
            cachedAt = now;
        }

        double[] out = new double[HEADER + limit * STRIDE];
        for (int i = 0; i < 16; i++) out[1 + i] = cells[i];
        out[17] = cachedOwnBed;
        double furthest = range * range;
        int count = 0;
        for (int i = 0; i < cacheCount && count < limit; i++) {
            int at = i * CACHED;
            if (put(out, count, eye, furthest, cache[at], cache[at + 1], cache[at + 2], cache[at + 3],
                    cache[at + 4], cache[at + 5], (int) cache[at + 6], (int) cache[at + 7],
                    (int) cache[at + 8])) count++;
        }
        boolean carts = (kindMask & ((1 << CHEST_MINECART) | (1 << HOPPER_MINECART) | (1 << CHEST_BOAT))) != 0;
        if (carts) for (Entity entity : level.entitiesForRendering()) {
            if (count >= limit) break;
            if (entity == null || entity.isRemoved()) continue;
            int kind = entityKind(entity);
            if (kind < 0 || (kindMask & (1 << kind)) == 0) continue;
            Vec3 at = entity.getPosition(partialTick);
            double half = entity.getBbWidth() * 0.5, height = entity.getBbHeight();
            if (put(out, count, eye, furthest, at.x - half, at.y, at.z - half, at.x + half, at.y + height,
                    at.z + half, kind, entity.getId() | ENTITY_BIT, -1)) count++;
        }
        out[0] = count;
        return out;
    }

    private static boolean put(double[] out, int row, Vec3 eye, double furthest, double x0, double y0,
                               double z0, double x1, double y1, double z1, int kind, int id, int extra) {
        double cx = (x0 + x1) * 0.5 - eye.x, cy = (y0 + y1) * 0.5 - eye.y, cz = (z0 + z1) * 0.5 - eye.z;
        double squared = cx * cx + cy * cy + cz * cz;
        if (!(squared <= furthest)) return false;
        int base = HEADER + row * STRIDE;
        out[base] = x0 - eye.x;
        out[base + 1] = y0 - eye.y;
        out[base + 2] = z0 - eye.z;
        out[base + 3] = x1 - x0;
        out[base + 4] = y1 - y0;
        out[base + 5] = z1 - z0;
        out[base + 6] = Math.sqrt(squared);
        out[base + 7] = kind;
        out[base + 8] = id;
        out[base + 9] = extra;
        return true;
    }

    private static void scan(ClientLevel level, int centreX, int centreZ, int radius, int mask, boolean beds) {
        boolean containers = (mask & ((1 << CHEST_MINECART) - 1)) != 0;
        if (!containers && !beds) return;
        for (int cx = centreX - radius; cx <= centreX + radius; cx++) {
            for (int cz = centreZ - radius; cz <= centreZ + radius; cz++) {
                LevelChunk chunk = level.getChunkSource().getChunk(cx, cz, ChunkStatus.FULL, false);
                if (chunk == null || chunk instanceof EmptyLevelChunk) continue;
                if (containers) for (BlockEntity entity : chunk.getBlockEntities().values()) {
                    if (entity == null || entity.isRemoved()) continue;
                    BlockState state = entity.getBlockState();
                    int kind = blockKind(entity, state);
                    if (kind < 0 || (mask & (1 << kind)) == 0) continue;
                    container(level, entity.getBlockPos(), state, kind);
                }
                if (beds) beds(chunk, cx, cz);
            }
        }
    }

    private static void cache(double x0, double y0, double z0, double x1, double y1, double z1,
                              int kind, int id, int extra) {
        if ((cacheCount + 1) * CACHED > cache.length)
            cache = java.util.Arrays.copyOf(cache, Math.max(64 * CACHED, cache.length * 2));
        int at = cacheCount++ * CACHED;
        cache[at] = x0; cache[at + 1] = y0; cache[at + 2] = z0;
        cache[at + 3] = x1; cache[at + 4] = y1; cache[at + 5] = z1;
        cache[at + 6] = kind; cache[at + 7] = id; cache[at + 8] = extra;
    }

    private static int blockKind(BlockEntity entity, BlockState state) {


        if (entity instanceof TrappedChestBlockEntity) return TRAPPED_CHEST;
        if (entity instanceof ChestBlockEntity)
            return state.getBlock() instanceof CopperChestBlock ? COPPER_CHEST : CHEST;
        if (entity instanceof EnderChestBlockEntity) return ENDER_CHEST;
        if (entity instanceof ShulkerBoxBlockEntity) return SHULKER_BOX;
        if (entity instanceof BarrelBlockEntity) return BARREL;
        if (entity instanceof HopperBlockEntity) return HOPPER;
        if (entity instanceof DispenserBlockEntity) return DISPENSER;
        if (entity instanceof AbstractFurnaceBlockEntity) return FURNACE;
        if (entity instanceof BrewingStandBlockEntity) return BREWING_STAND;
        if (entity instanceof CrafterBlockEntity) return CRAFTER;
        if (entity instanceof DecoratedPotBlockEntity) return DECORATED_POT;
        if (entity instanceof ShelfBlockEntity) return SHELF;
        return -1;
    }

    private static int entityKind(Entity entity) {
        if (entity instanceof MinecartChest) return CHEST_MINECART;
        if (entity instanceof MinecartHopper) return HOPPER_MINECART;
        if (entity instanceof AbstractChestBoat) return CHEST_BOAT;
        return -1;
    }

    private static void container(ClientLevel level, BlockPos pos, BlockState state, int kind) {
        AABB box = bounds(level, pos, state);


        if (state.getBlock() instanceof ChestBlock && state.hasProperty(ChestBlock.TYPE)) {
            ChestType type = state.getValue(ChestBlock.TYPE);
            if (type == ChestType.RIGHT) return;
            if (type == ChestType.LEFT) {
                BlockPos other = pos.relative(ChestBlock.getConnectedDirection(state));
                box = box.minmax(bounds(level, other, level.getBlockState(other)));
            }
        }
        cache(box.minX, box.minY, box.minZ, box.maxX, box.maxY, box.maxZ, kind, id(pos), -1);
    }

    private static AABB bounds(ClientLevel level, BlockPos pos, BlockState state) {
        VoxelShape shape = state.getShape(level, pos);
        if (shape.isEmpty()) return new AABB(pos);
        return shape.bounds().move(pos);
    }



    private static void beds(LevelChunk chunk, int cx, int cz) {
        LevelChunkSection[] sections = chunk.getSections();
        for (int i = 0; i < sections.length; i++) {
            LevelChunkSection section = sections[i];
            if (section == null || section.hasOnlyAir()) continue;
            if (!section.maybeHas(s -> s.getBlock() instanceof BedBlock)) continue;
            int baseY = chunk.getSectionYFromSectionIndex(i) << 4;
            for (int y = 0; y < 16; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
                BlockState state = section.getBlockState(x, y, z);
                Block block = state.getBlock();
                if (!(block instanceof BedBlock bed)) continue;
                if (state.getValue(BedBlock.PART) != BedPart.HEAD) continue;
                BlockPos head = new BlockPos((cx << 4) + x, baseY + y, (cz << 4) + z);
                Direction facing = state.getValue(BedBlock.FACING);
                BlockPos foot = head.relative(facing.getOpposite());
                double x0 = Math.min(head.getX(), foot.getX()), z0 = Math.min(head.getZ(), foot.getZ());
                double x1 = Math.max(head.getX(), foot.getX()) + 1, z1 = Math.max(head.getZ(), foot.getZ()) + 1;
                DyeColor colour = bed.getColor();
                cache(x0, head.getY(), z0, x1, head.getY() + BED_HEIGHT, z1, BED, id(head),
                      colour == null ? -1 : colour.getId());
            }
        }
    }

    private static int id(BlockPos pos) {
        long packed = pos.asLong();
        return (int) (packed ^ (packed >>> 32)) & ~ENTITY_BIT;
    }




    private static final Pattern TEAM_LINE = Pattern.compile(
        "\\b(RED|BLUE|GREEN|YELLOW|AQUA|WHITE|PINK|GRAY|GREY):\\s*(\\u2713|\\u2714|\\u2717|\\u2718|\\d+)");


    static boolean bedwars(Minecraft client, ClientLevel level) {
        ServerData server = client.getCurrentServer();
        if (server == null || server.ip == null) return false;
        if (!server.ip.toLowerCase(Locale.ROOT).contains("hypixel")) return false;
        Scoreboard board = level.getScoreboard();
        Objective sidebar = sidebar(client, board);
        if (sidebar == null) return false;
        if (!plain(sidebar.getDisplayName().getString()).contains("BED WARS")) return false;
        Collection<PlayerScoreEntry> scores = board.listPlayerScores(sidebar);
        for (PlayerScoreEntry entry : scores) {
            if (entry.isHidden()) continue;
            Component line = entry.display() != null ? entry.display()
                : PlayerTeam.formatNameForTeam(board.getPlayersTeam(entry.owner()), entry.ownerName());
            if (TEAM_LINE.matcher(plain(line.getString())).find()) return true;
        }
        return false;
    }



    private static Objective sidebar(Minecraft client, Scoreboard board) {
        Player player = client.player;
        if (player != null) {
            PlayerTeam team = board.getPlayersTeam(player.getScoreboardName());
            if (team != null) {
                Optional<TeamColor> colour = team.getColor();
                if (colour.isPresent() && colour.get().displaySlot() != null) {
                    Objective own = board.getDisplayObjective(colour.get().displaySlot());
                    if (own != null) return own;
                }
            }
        }
        return board.getDisplayObjective(DisplaySlot.SIDEBAR);
    }

    private static String plain(String text) {
        return text == null ? "" : text.replaceAll("§.", "").toUpperCase(Locale.ROOT);
    }




    static int ownBedColor(Minecraft client) {
        Player player = client.player;
        if (player == null) return -1;
        PlayerTeam team = player.getTeam();
        if (team == null) return -1;
        TeamColor colour = team.getColor().orElse(null);
        if (colour == null) colour = byRgb(firstColour(team.getPlayerPrefix()));
        return colour == null ? -1 : bedFor(colour);
    }

    private static int firstColour(Component component) {
        if (component == null) return -1;
        TextColor own = component.getStyle().getColor();
        if (own != null) return own.getValue() & 0xFFFFFF;
        for (Component child : component.getSiblings()) {
            int found = firstColour(child);
            if (found >= 0) return found;
        }
        return -1;
    }

    private static TeamColor byRgb(int rgb) {
        if (rgb < 0) return null;
        for (TeamColor colour : TeamColor.VALUES) if ((colour.rgb() & 0xFFFFFF) == rgb) return colour;
        return null;
    }


    private static int bedFor(TeamColor colour) {


        DyeColor dye;
        if (colour == TeamColor.RED || colour == TeamColor.DARK_RED) dye = DyeColor.RED;
        else if (colour == TeamColor.BLUE || colour == TeamColor.DARK_BLUE) dye = DyeColor.BLUE;
        else if (colour == TeamColor.GREEN) dye = DyeColor.LIME;
        else if (colour == TeamColor.DARK_GREEN) dye = DyeColor.GREEN;
        else if (colour == TeamColor.YELLOW || colour == TeamColor.GOLD) dye = DyeColor.YELLOW;
        else if (colour == TeamColor.AQUA || colour == TeamColor.DARK_AQUA) dye = DyeColor.CYAN;
        else if (colour == TeamColor.WHITE) dye = DyeColor.WHITE;
        else if (colour == TeamColor.LIGHT_PURPLE) dye = DyeColor.PINK;
        else if (colour == TeamColor.DARK_PURPLE) dye = DyeColor.PURPLE;
        else if (colour == TeamColor.GRAY || colour == TeamColor.DARK_GRAY) dye = DyeColor.GRAY;
        else if (colour == TeamColor.BLACK) dye = DyeColor.BLACK;
        else return -1;
        return dye.getId();
    }
}
