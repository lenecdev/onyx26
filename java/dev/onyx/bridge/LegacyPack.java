package dev.onyx.bridge;

import com.mojang.blaze3d.platform.NativeImage;
import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.DataOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.Optional;
import java.util.Set;
import java.util.concurrent.ConcurrentHashMap;
import java.util.regex.Matcher;
import java.util.regex.Pattern;
import java.util.zip.CRC32;
import java.util.zip.Deflater;
import net.minecraft.client.Minecraft;
import net.minecraft.resources.Identifier;
import net.minecraft.server.packs.PackLocationInfo;
import net.minecraft.server.packs.PackResources;
import net.minecraft.server.packs.PackType;
import net.minecraft.server.packs.metadata.MetadataSectionType;
import net.minecraft.server.packs.repository.KnownPack;
import net.minecraft.server.packs.repository.Pack;
import net.minecraft.server.packs.resources.IoSupplier;




















public final class LegacyPack implements PackResources {

    private static final int LAST_LEGACY_FORMAT = 3;
    private static final String NAMESPACE = "minecraft";
    private static final Pattern FORMAT = Pattern.compile("\"pack_format\"\\s*:\\s*(\\d+)");


    private static final String[] HIDDEN = {
        "blockstates/", "models/", "shaders/", "sounds.json",

        "textures/entity/chest/", "textures/entity/horse/",



        "textures/gui/title/", "texts/"
    };







    private static final String RENAMES = String.join(" ",
        "blocks/anvil_base=block/anvil", "blocks/anvil_top_damaged_0=block/anvil_top",
        "blocks/anvil_top_damaged_1=block/chipped_anvil_top", "blocks/anvil_top_damaged_2=block/damaged_anvil_top",
        "blocks/brick=block/bricks", "blocks/cobblestone_mossy=block/mossy_cobblestone",
        "blocks/command_block=block/command_block_front,block/command_block_back,block/command_block_side",
        "blocks/comparator_off=block/comparator", "blocks/deadbush=block/dead_bush",
        "blocks/dirt_podzol_side=block/podzol_side", "blocks/dirt_podzol_top=block/podzol_top",
        "blocks/dispenser_front_horizontal=block/dispenser_front", "blocks/dropper_front_horizontal=block/dropper_front",
        "blocks/door_wood_lower=block/oak_door_bottom", "blocks/door_wood_upper=block/oak_door_top",
        "blocks/door_iron_lower=block/iron_door_bottom", "blocks/door_iron_upper=block/iron_door_top",
        "blocks/door_spruce_lower=block/spruce_door_bottom", "blocks/door_spruce_upper=block/spruce_door_top",
        "blocks/door_birch_lower=block/birch_door_bottom", "blocks/door_birch_upper=block/birch_door_top",
        "blocks/door_jungle_lower=block/jungle_door_bottom", "blocks/door_jungle_upper=block/jungle_door_top",
        "blocks/door_acacia_lower=block/acacia_door_bottom", "blocks/door_acacia_upper=block/acacia_door_top",
        "blocks/door_dark_oak_lower=block/dark_oak_door_bottom", "blocks/door_dark_oak_upper=block/dark_oak_door_top",
        "blocks/double_plant_fern_bottom=block/large_fern_bottom", "blocks/double_plant_fern_top=block/large_fern_top",
        "blocks/double_plant_grass_bottom=block/tall_grass_bottom", "blocks/double_plant_grass_top=block/tall_grass_top",
        "blocks/double_plant_paeonia_bottom=block/peony_bottom", "blocks/double_plant_paeonia_top=block/peony_top",
        "blocks/double_plant_rose_bottom=block/rose_bush_bottom", "blocks/double_plant_rose_top=block/rose_bush_top",
        "blocks/double_plant_syringa_bottom=block/lilac_bottom", "blocks/double_plant_syringa_top=block/lilac_top",
        "blocks/double_plant_sunflower_back=block/sunflower_back", "blocks/double_plant_sunflower_bottom=block/sunflower_bottom",
        "blocks/double_plant_sunflower_front=block/sunflower_front", "blocks/double_plant_sunflower_top=block/sunflower_top",
        "blocks/endframe_eye=block/end_portal_frame_eye", "blocks/endframe_side=block/end_portal_frame_side",
        "blocks/endframe_top=block/end_portal_frame_top",
        "blocks/farmland_dry=block/farmland", "blocks/farmland_wet=block/farmland_moist",
        "blocks/fire_layer_0=block/fire_0", "blocks/fire_layer_1=block/fire_1",
        "blocks/flower_allium=block/allium", "blocks/flower_blue_orchid=block/blue_orchid",
        "blocks/flower_dandelion=block/dandelion", "blocks/flower_houstonia=block/azure_bluet",
        "blocks/flower_oxeye_daisy=block/oxeye_daisy", "blocks/flower_rose=block/poppy",
        "blocks/flower_tulip_orange=block/orange_tulip", "blocks/flower_tulip_pink=block/pink_tulip",
        "blocks/flower_tulip_red=block/red_tulip", "blocks/flower_tulip_white=block/white_tulip",
        "blocks/furnace_front_off=block/furnace_front",
        "blocks/grass_side=block/grass_block_side", "blocks/grass_side_overlay=block/grass_block_side_overlay",
        "blocks/grass_side_snowed=block/grass_block_snow", "blocks/grass_top=block/grass_block_top",
        "blocks/hardened_clay=block/terracotta", "blocks/ice_packed=block/packed_ice",
        "blocks/itemframe_background=block/item_frame",
        "blocks/leaves_oak=block/oak_leaves", "blocks/leaves_spruce=block/spruce_leaves",
        "blocks/leaves_birch=block/birch_leaves", "blocks/leaves_jungle=block/jungle_leaves",
        "blocks/leaves_acacia=block/acacia_leaves", "blocks/leaves_big_oak=block/dark_oak_leaves",
        "blocks/log_oak=block/oak_log", "blocks/log_oak_top=block/oak_log_top",
        "blocks/log_spruce=block/spruce_log", "blocks/log_spruce_top=block/spruce_log_top",
        "blocks/log_birch=block/birch_log", "blocks/log_birch_top=block/birch_log_top",
        "blocks/log_jungle=block/jungle_log", "blocks/log_jungle_top=block/jungle_log_top",
        "blocks/log_acacia=block/acacia_log", "blocks/log_acacia_top=block/acacia_log_top",
        "blocks/log_big_oak=block/dark_oak_log", "blocks/log_big_oak_top=block/dark_oak_log_top",
        "blocks/melon_stem_connected=block/attached_melon_stem", "blocks/melon_stem_disconnected=block/melon_stem",
        "blocks/pumpkin_stem_connected=block/attached_pumpkin_stem", "blocks/pumpkin_stem_disconnected=block/pumpkin_stem",
        "blocks/mob_spawner=block/spawner",
        "blocks/mushroom_block_skin_brown=block/brown_mushroom_block", "blocks/mushroom_block_skin_red=block/red_mushroom_block",
        "blocks/mushroom_block_skin_stem=block/mushroom_stem",
        "blocks/mushroom_brown=block/brown_mushroom", "blocks/mushroom_red=block/red_mushroom",
        "blocks/nether_brick=block/nether_bricks", "blocks/red_nether_brick=block/red_nether_bricks",
        "blocks/noteblock=block/note_block", "blocks/observer_back_lit=block/observer_back_on",
        "blocks/piston_top_normal=block/piston_top",
        "blocks/planks_oak=block/oak_planks", "blocks/planks_spruce=block/spruce_planks",
        "blocks/planks_birch=block/birch_planks", "blocks/planks_jungle=block/jungle_planks",
        "blocks/planks_acacia=block/acacia_planks", "blocks/planks_big_oak=block/dark_oak_planks",
        "blocks/portal=block/nether_portal",
        "blocks/prismarine_dark=block/dark_prismarine", "blocks/prismarine_rough=block/prismarine",
        "blocks/pumpkin_face_off=block/carved_pumpkin", "blocks/pumpkin_face_on=block/jack_o_lantern",
        "blocks/purpur_pillar=block/purpur_pillar_side",
        "blocks/quartz_block_chiseled=block/chiseled_quartz_block", "blocks/quartz_block_chiseled_top=block/chiseled_quartz_block_top",
        "blocks/quartz_block_lines=block/quartz_pillar_side", "blocks/quartz_block_lines_top=block/quartz_pillar_top",
        "blocks/quartz_ore=block/nether_quartz_ore",
        "blocks/rail_normal=block/rail", "blocks/rail_normal_turned=block/rail_corner",
        "blocks/rail_golden=block/powered_rail", "blocks/rail_golden_powered=block/powered_rail_on",
        "blocks/rail_detector=block/detector_rail", "blocks/rail_detector_powered=block/detector_rail_on",
        "blocks/rail_activator=block/activator_rail", "blocks/rail_activator_powered=block/activator_rail_on",
        "blocks/red_sandstone_carved=block/chiseled_red_sandstone", "blocks/red_sandstone_normal=block/red_sandstone",
        "blocks/red_sandstone_smooth=block/cut_red_sandstone",
        "blocks/redstone_dust_line=block/redstone_dust_line0", "blocks/redstone_dust_line_overlay=block/redstone_dust_overlay",
        "blocks/redstone_lamp_off=block/redstone_lamp", "blocks/redstone_torch_on=block/redstone_torch",
        "blocks/reeds=block/sugar_cane", "blocks/repeater_off=block/repeater",
        "blocks/sandstone_carved=block/chiseled_sandstone", "blocks/sandstone_normal=block/sandstone",
        "blocks/sandstone_smooth=block/cut_sandstone",
        "blocks/sapling_oak=block/oak_sapling", "blocks/sapling_spruce=block/spruce_sapling",
        "blocks/sapling_birch=block/birch_sapling", "blocks/sapling_jungle=block/jungle_sapling",
        "blocks/sapling_acacia=block/acacia_sapling", "blocks/sapling_roofed_oak=block/dark_oak_sapling",
        "blocks/slime=block/slime_block", "blocks/sponge_wet=block/wet_sponge",
        "blocks/stone_andesite=block/andesite", "blocks/stone_andesite_smooth=block/polished_andesite",
        "blocks/stone_diorite=block/diorite", "blocks/stone_diorite_smooth=block/polished_diorite",
        "blocks/stone_granite=block/granite", "blocks/stone_granite_smooth=block/polished_granite",
        "blocks/stone_slab_side=block/smooth_stone_slab_side", "blocks/stone_slab_top=block/smooth_stone",
        "blocks/stonebrick=block/stone_bricks", "blocks/stonebrick_carved=block/chiseled_stone_bricks",
        "blocks/stonebrick_cracked=block/cracked_stone_bricks", "blocks/stonebrick_mossy=block/mossy_stone_bricks",
        "blocks/tallgrass=block/short_grass", "blocks/torch_on=block/torch", "blocks/trapdoor=block/oak_trapdoor",
        "blocks/trip_wire=block/tripwire", "blocks/trip_wire_source=block/tripwire_hook",
        "blocks/waterlily=block/lily_pad", "blocks/web=block/cobweb",
        "items/apple_golden=item/golden_apple", "items/beef_cooked=item/cooked_beef", "items/beef_raw=item/beef",
        "items/boat=item/oak_boat", "items/book_enchanted=item/enchanted_book", "items/book_normal=item/book",
        "items/book_writable=item/writable_book", "items/book_written=item/written_book", "items/bow_standby=item/bow",
        "items/bucket_empty=item/bucket", "items/bucket_lava=item/lava_bucket", "items/bucket_milk=item/milk_bucket",
        "items/bucket_water=item/water_bucket", "items/carrot_golden=item/golden_carrot",
        "items/chicken_cooked=item/cooked_chicken", "items/chicken_raw=item/chicken",
        "items/door_wood=item/oak_door", "items/door_iron=item/iron_door", "items/door_spruce=item/spruce_door",
        "items/door_birch=item/birch_door", "items/door_jungle=item/jungle_door", "items/door_acacia=item/acacia_door",
        "items/door_dark_oak=item/dark_oak_door",
        "items/dye_powder_black=item/ink_sac", "items/dye_powder_blue=item/lapis_lazuli",
        "items/dye_powder_brown=item/cocoa_beans", "items/dye_powder_white=item/bone_meal",
        "items/fireball=item/fire_charge", "items/fireworks=item/firework_rocket",
        "items/fireworks_charge=item/firework_star", "items/fireworks_charge_overlay=item/firework_star_overlay",
        "items/fish_clownfish_raw=item/tropical_fish", "items/fish_cod_cooked=item/cooked_cod", "items/fish_cod_raw=item/cod",
        "items/fish_pufferfish_raw=item/pufferfish", "items/fish_salmon_cooked=item/cooked_salmon",
        "items/fish_salmon_raw=item/salmon", "items/fishing_rod_uncast=item/fishing_rod",
        "items/gold_axe=item/golden_axe", "items/gold_hoe=item/golden_hoe", "items/gold_pickaxe=item/golden_pickaxe",
        "items/gold_shovel=item/golden_shovel", "items/gold_sword=item/golden_sword",
        "items/gold_helmet=item/golden_helmet", "items/gold_chestplate=item/golden_chestplate",
        "items/gold_leggings=item/golden_leggings", "items/gold_boots=item/golden_boots",
        "items/gold_horse_armor=item/golden_horse_armor",
        "items/wood_axe=item/wooden_axe", "items/wood_hoe=item/wooden_hoe", "items/wood_pickaxe=item/wooden_pickaxe",
        "items/wood_shovel=item/wooden_shovel", "items/wood_sword=item/wooden_sword",
        "items/map_empty=item/map", "items/map_filled=item/filled_map",
        "items/melon=item/melon_slice", "items/melon_speckled=item/glistering_melon_slice",
        "items/minecart_normal=item/minecart", "items/minecart_chest=item/chest_minecart",
        "items/minecart_furnace=item/furnace_minecart", "items/minecart_hopper=item/hopper_minecart",
        "items/minecart_tnt=item/tnt_minecart", "items/minecart_command_block=item/command_block_minecart",
        "items/mutton_cooked=item/cooked_mutton", "items/mutton_raw=item/mutton", "items/netherbrick=item/nether_brick",
        "items/porkchop_cooked=item/cooked_porkchop", "items/porkchop_raw=item/porkchop",
        "items/potato_baked=item/baked_potato", "items/potato_poisonous=item/poisonous_potato",
        "items/potion_bottle_drinkable=item/potion", "items/potion_bottle_empty=item/glass_bottle",
        "items/potion_bottle_splash=item/splash_potion",
        "items/rabbit_cooked=item/cooked_rabbit", "items/rabbit_raw=item/rabbit",
        "items/redstone_dust=item/redstone", "items/reeds=item/sugar_cane",
        "items/seeds_melon=item/melon_seeds", "items/seeds_pumpkin=item/pumpkin_seeds", "items/seeds_wheat=item/wheat_seeds",
        "items/sign=item/oak_sign", "items/slimeball=item/slime_ball",
        "items/spider_eye_fermented=item/fermented_spider_eye", "items/wooden_armorstand=item/armor_stand",
        "models/armor/leather_layer_1=entity/equipment/humanoid/leather",
        "models/armor/leather_layer_1_overlay=entity/equipment/humanoid/leather_overlay",
        "models/armor/leather_layer_2=entity/equipment/humanoid_leggings/leather",
        "models/armor/leather_layer_2_overlay=entity/equipment/humanoid_leggings/leather_overlay",
        "models/armor/chainmail_layer_1=entity/equipment/humanoid/chainmail",
        "models/armor/chainmail_layer_2=entity/equipment/humanoid_leggings/chainmail",
        "models/armor/iron_layer_1=entity/equipment/humanoid/iron",
        "models/armor/iron_layer_2=entity/equipment/humanoid_leggings/iron",
        "models/armor/gold_layer_1=entity/equipment/humanoid/gold",
        "models/armor/gold_layer_2=entity/equipment/humanoid_leggings/gold",
        "models/armor/diamond_layer_1=entity/equipment/humanoid/diamond",
        "models/armor/diamond_layer_2=entity/equipment/humanoid_leggings/diamond",
        "misc/enchanted_item_glint=misc/enchanted_glint_item,misc/enchanted_glint_armor",
        "entity/steve=entity/player/wide/steve", "entity/alex=entity/player/slim/alex",
        "entity/arrow=entity/projectiles/arrow");


    private static final String[] LEGACY_DIRS = {"blocks", "items", "models/armor", "misc", "entity"};
    private static final String[] COLORS = {"white", "orange", "magenta", "light_blue", "yellow", "lime", "pink",
        "gray", "silver", "cyan", "purple", "blue", "brown", "green", "red", "black"};
    private static final Map<String, String[]> RENAME = renames();






    private static final String WIDGETS = "hud/hotbar 0 0 182 22,hud/hotbar_selection 0 22 24 23,"
        + "widget/button_disabled 0 46 200 20,widget/button 0 66 200 20,widget/button_highlighted 0 86 200 20";
    private static final String ICONS = icons();

    private final PackResources inner;
    private volatile Map<String, IoSupplier<InputStream>> index;
    private final Map<String, int[]> sheets = new ConcurrentHashMap<>();

    private LegacyPack(PackResources inner) { this.inner = inner; }


    public static PackResources wrap(PackResources resources) {
        if (resources == null || resources instanceof LegacyPack) return resources;
        try {
            if (!legacy(resources)) return resources;
            System.err.println("[onyx] Translating legacy resource pack " + resources.packId());
            return new LegacyPack(resources);
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Legacy pack check failed for " + resources.packId() + ": ", error);
            return resources;
        }
    }





    public static void refresh() {
        try {
            Minecraft client = Minecraft.getInstance();
            if (client == null) return;
            boolean any = false;
            for (Pack pack : List.copyOf(client.getResourcePackRepository().getSelectedPacks())) {
                try (PackResources opened = pack.open()) {
                    if (opened instanceof LegacyPack) { any = true; break; }
                }
            }
            if (any) client.execute(client::reloadResourcePacks);
        } catch (Throwable error) {
            NativeBridge.warnOnce("[onyx] Legacy pack refresh failed: ", error);
        }
    }

    private static boolean legacy(PackResources resources) throws IOException {
        IoSupplier<InputStream> meta = resources.getRootResource("pack.mcmeta");
        if (meta == null) return false;
        String text;
        try (InputStream in = meta.get()) { text = new String(in.readAllBytes(), StandardCharsets.UTF_8); }
        Matcher format = FORMAT.matcher(text);
        return format.find() && Integer.parseInt(format.group(1)) <= LAST_LEGACY_FORMAT;
    }



    @Override public IoSupplier<InputStream> getRootResource(String... path) { return inner.getRootResource(path); }

    @Override
    public IoSupplier<InputStream> getResource(PackType type, Identifier id) {
        if (type != PackType.CLIENT_RESOURCES || !NAMESPACE.equals(id.getNamespace())) return inner.getResource(type, id);
        String path = id.getPath();
        if (hidden(path)) return null;
        IoSupplier<InputStream> translated = index().get(path);
        return translated != null ? translated : inner.getResource(type, id);
    }

    @Override
    public void listResources(PackType type, String namespace, String path, ResourceOutput output) {
        if (type != PackType.CLIENT_RESOURCES || !NAMESPACE.equals(namespace)) {
            inner.listResources(type, namespace, path, output);
            return;
        }
        Map<String, IoSupplier<InputStream>> translated = index();
        inner.listResources(type, namespace, path, (id, supplier) -> {
            if (!hidden(id.getPath()) && !translated.containsKey(id.getPath())) output.accept(id, supplier);
        });
        String prefix = path.endsWith("/") ? path : path + "/";
        translated.forEach((key, supplier) -> {
            if (key.startsWith(prefix)) output.accept(Identifier.fromNamespaceAndPath(NAMESPACE, key), supplier);
        });
    }

    @Override public Set<String> getNamespaces(PackType type) { return inner.getNamespaces(type); }
    @Override public <T> T getMetadataSection(MetadataSectionType<T> type) throws IOException { return inner.getMetadataSection(type); }
    @Override public PackLocationInfo location() { return inner.location(); }
    @Override public String packId() { return inner.packId(); }
    @Override public Optional<KnownPack> knownPackInfo() { return inner.knownPackInfo(); }
    @Override public void close() { sheets.clear(); inner.close(); }



    private static boolean hidden(String path) {
        for (String prefix : HIDDEN) if (path.startsWith(prefix)) return true;
        return false;
    }


    private Map<String, IoSupplier<InputStream>> index() {
        Map<String, IoSupplier<InputStream>> built = index;
        if (built != null) return built;
        synchronized (this) {
            if (index != null) return index;
            built = new HashMap<>();
            try { build(built); }
            catch (Throwable error) { NativeBridge.warnOnce("[onyx] Legacy pack " + packId() + " left partly untranslated: ", error); }
            index = built;
            return built;
        }
    }

    private void build(Map<String, IoSupplier<InputStream>> out) {
        for (String dir : LEGACY_DIRS) {
            inner.listResources(PackType.CLIENT_RESOURCES, NAMESPACE, "textures/" + dir, (id, supplier) -> {
                String file = id.getPath().substring("textures/".length());
                int slash = file.lastIndexOf('/'), dot = file.indexOf('.', slash);
                if (dot < 0) return;
                String name = file.substring(0, dot), extension = file.substring(dot);
                if (name.equals("items/compass") || name.equals("items/clock")) {

                    if (extension.equals(".png")) frames(out, supplier, name.substring("items/".length()),
                        name.equals("items/compass") ? 32 : 64);
                    return;
                }
                String[] targets = RENAME.get(name);
                if (targets == null) {
                    if (name.startsWith("blocks/")) targets = new String[] {"block/" + name.substring(7)};
                    else if (name.startsWith("items/")) targets = new String[] {"item/" + name.substring(6)};
                    else return;
                }
                IoSupplier<InputStream> source = supplier;


                if ((name.equals("blocks/water_still") || name.equals("blocks/water_flow")) && extension.equals(".png"))
                    source = () -> new ByteArrayInputStream(grayscale(supplier));
                for (String target : targets) out.putIfAbsent("textures/" + target + extension, source);
            });
        }
        sprites(out, "textures/gui/widgets.png", WIDGETS);
        sprites(out, "textures/gui/icons.png", ICONS);
    }

    private void frames(Map<String, IoSupplier<InputStream>> out, IoSupplier<InputStream> strip, String item, int count) {
        for (int i = 0; i < count; i++) {
            int frame = i;
            out.putIfAbsent(String.format("textures/item/%s_%02d.png", item, i), () -> {
                int[] image = decode(strip);
                int size = image[0], available = Math.max(1, image[1] / size);
                return new ByteArrayInputStream(crop(image, 0, frame * available / count * size, size, size));
            });
        }
    }

    private void sprites(Map<String, IoSupplier<InputStream>> out, String sheet, String table) {
        IoSupplier<InputStream> source = inner.getResource(PackType.CLIENT_RESOURCES, Identifier.fromNamespaceAndPath(NAMESPACE, sheet));
        if (source == null) return;
        for (String entry : table.split(",")) {
            String[] field = entry.trim().split(" ");
            String path = "textures/gui/sprites/" + field[0] + ".png";
            int x = Integer.parseInt(field[1]), y = Integer.parseInt(field[2]);
            int w = Integer.parseInt(field[3]), h = Integer.parseInt(field[4]);
            out.putIfAbsent(path, () -> {
                int[] image = sheets.computeIfAbsent(sheet, key -> {
                    try { return decode(source); }
                    catch (IOException error) { throw new java.io.UncheckedIOException(error); }
                });

                int scale = Math.max(1, image[0] / 256);
                return new ByteArrayInputStream(crop(image, x * scale, y * scale, w * scale, h * scale));
            });


            byte[] meta = vanilla("assets/minecraft/" + path + ".mcmeta");
            if (meta != null) out.putIfAbsent(path + ".mcmeta", () -> new ByteArrayInputStream(meta));
        }
    }

    private static byte[] vanilla(String path) {
        try (InputStream in = LegacyPack.class.getClassLoader().getResourceAsStream(path)) {
            return in == null ? null : in.readAllBytes();
        } catch (IOException error) {
            return null;
        }
    }




    private static int[] decode(IoSupplier<InputStream> source) throws IOException {
        try (InputStream in = source.get()) {
            NativeImage image = NativeImage.read(in);
            try {
                int w = image.getWidth(), h = image.getHeight();
                int[] out = new int[2 + w * h];
                out[0] = w; out[1] = h;
                for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) out[2 + y * w + x] = image.getPixel(x, y);
                return out;
            } finally {
                image.close();
            }
        }
    }

    private static byte[] crop(int[] image, int x, int y, int w, int h) throws IOException {
        int width = image[0], height = image[1];
        int[] pixels = new int[w * h];
        for (int row = 0; row < h; row++) for (int col = 0; col < w; col++) {
            int sx = x + col, sy = y + row;
            if (sx < width && sy < height) pixels[row * w + col] = image[2 + sy * width + sx];
        }
        return png(w, h, pixels);
    }


    private static byte[] grayscale(IoSupplier<InputStream> source) throws IOException {
        int[] image = decode(source);
        int w = image[0], h = image[1];
        int[] pixels = new int[w * h];
        for (int i = 0; i < pixels.length; i++) {
            int argb = image[2 + i];
            int v = Math.max((argb >> 16) & 255, Math.max((argb >> 8) & 255, argb & 255));
            pixels[i] = (argb & 0xFF000000) | v << 16 | v << 8 | v;
        }
        return png(w, h, pixels);
    }

    private static byte[] png(int w, int h, int[] argb) throws IOException {
        byte[] raw = new byte[h * (1 + w * 4)];
        int at = 0;
        for (int y = 0; y < h; y++) {
            raw[at++] = 0;
            for (int x = 0; x < w; x++) {
                int p = argb[y * w + x];
                raw[at++] = (byte) (p >> 16); raw[at++] = (byte) (p >> 8); raw[at++] = (byte) p; raw[at++] = (byte) (p >>> 24);
            }
        }
        Deflater deflater = new Deflater();
        deflater.setInput(raw);
        deflater.finish();
        ByteArrayOutputStream compressed = new ByteArrayOutputStream();
        byte[] buffer = new byte[8192];
        while (!deflater.finished()) compressed.write(buffer, 0, deflater.deflate(buffer));
        deflater.end();
        ByteArrayOutputStream file = new ByteArrayOutputStream();
        DataOutputStream data = new DataOutputStream(file);
        data.write(new byte[] {(byte) 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'});
        ByteArrayOutputStream header = new ByteArrayOutputStream();
        DataOutputStream fields = new DataOutputStream(header);
        fields.writeInt(w); fields.writeInt(h);
        fields.write(new byte[] {8, 6, 0, 0, 0});
        chunk(data, "IHDR", header.toByteArray());
        chunk(data, "IDAT", compressed.toByteArray());
        chunk(data, "IEND", new byte[0]);
        return file.toByteArray();
    }

    private static void chunk(DataOutputStream out, String type, byte[] body) throws IOException {
        byte[] name = type.getBytes(StandardCharsets.US_ASCII);
        CRC32 crc = new CRC32();
        crc.update(name);
        crc.update(body);
        out.writeInt(body.length);
        out.write(name);
        out.write(body);
        out.writeInt((int) crc.getValue());
    }



    private static Map<String, String[]> renames() {
        Map<String, String[]> table = new HashMap<>();
        for (String entry : RENAMES.split(" ")) {
            int eq = entry.indexOf('=');
            table.put(entry.substring(0, eq), entry.substring(eq + 1).split(","));
        }
        for (String color : COLORS) {
            String modern = color.equals("silver") ? "light_gray" : color;
            table.put("blocks/wool_colored_" + color, new String[] {"block/" + modern + "_wool"});
            table.put("blocks/glass_" + color, new String[] {"block/" + modern + "_stained_glass"});
            table.put("blocks/glass_pane_top_" + color, new String[] {"block/" + modern + "_stained_glass_pane_top"});
            table.put("blocks/hardened_clay_stained_" + color, new String[] {"block/" + modern + "_terracotta"});

            table.putIfAbsent("items/dye_powder_" + color, new String[] {"item/" + modern + "_dye"});
        }
        for (String disc : new String[] {"11", "13", "blocks", "cat", "chirp", "far", "mall", "mellohi", "stal", "strad", "wait", "ward"})
            table.put("items/record_" + disc, new String[] {"item/music_disc_" + disc});
        for (String crop : new String[] {"wheat", "carrots", "potatoes", "beetroots", "nether_wart", "cocoa"})
            for (int stage = 0; stage < 8; stage++)
                table.put("blocks/" + crop + "_stage_" + stage, new String[] {"block/" + crop + "_stage" + stage});
        return table;
    }


    private static String icons() {
        StringBuilder table = new StringBuilder("hud/crosshair 0 0 15 15");
        String[] hearts = {"container", "16", "container_blinking", "25", "full", "52", "half", "61",
            "full_blinking", "70", "half_blinking", "79", "poisoned_full", "88", "poisoned_half", "97",
            "poisoned_full_blinking", "106", "poisoned_half_blinking", "115", "withered_full", "124",
            "withered_half", "133", "withered_full_blinking", "142", "withered_half_blinking", "151",
            "absorbing_full", "160", "absorbing_half", "169", "absorbing_full_blinking", "160", "absorbing_half_blinking", "169"};
        for (int i = 0; i < hearts.length; i += 2) {
            String name = hearts[i], x = hearts[i + 1];
            table.append(",hud/heart/").append(name).append(' ').append(x).append(" 0 9 9");


            String hardcore = name.startsWith("container") ? name.replace("container", "container_hardcore")
                : name.contains("_") && !name.startsWith("full") && !name.startsWith("half")
                    ? name.replaceFirst("_", "_hardcore_") : "hardcore_" + name;
            table.append(",hud/heart/").append(hardcore).append(' ').append(x).append(" 45 9 9");
        }
        table.append(",hud/heart/vehicle_container 52 9 9 9,hud/heart/vehicle_full 88 9 9 9,hud/heart/vehicle_half 97 9 9 9")
            .append(",hud/armor_empty 16 9 9 9,hud/armor_half 25 9 9 9,hud/armor_full 34 9 9 9")
            .append(",hud/air 16 18 9 9,hud/air_bursting 25 18 9 9")
            .append(",hud/food_empty 16 27 9 9,hud/food_empty_hunger 133 27 9 9")
            .append(",hud/food_full 52 27 9 9,hud/food_half 61 27 9 9")
            .append(",hud/food_full_hunger 88 27 9 9,hud/food_half_hunger 97 27 9 9")
            .append(",hud/experience_bar_background 0 64 182 5,hud/experience_bar_progress 0 69 182 5")
            .append(",hud/jump_bar_background 0 84 182 5,hud/jump_bar_progress 0 89 182 5");
        return table.toString();
    }
}
