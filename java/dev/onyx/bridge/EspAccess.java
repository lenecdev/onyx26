package dev.onyx.bridge;

import net.minecraft.client.Camera;
import net.minecraft.client.Minecraft;
import net.minecraft.client.gui.GuiGraphicsExtractor;
import net.minecraft.client.multiplayer.ClientLevel;
import net.minecraft.client.renderer.state.gui.GuiRenderState;
import net.minecraft.client.renderer.texture.TextureAtlas;
import net.minecraft.client.renderer.texture.TextureAtlasSprite;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.data.AtlasIds;
import net.minecraft.resources.Identifier;
import net.minecraft.world.entity.Entity;
import net.minecraft.world.entity.EquipmentSlot;
import net.minecraft.world.entity.LivingEntity;
import net.minecraft.world.entity.item.ItemEntity;
import net.minecraft.world.entity.monster.Enemy;
import net.minecraft.world.level.ClipContext;
import net.minecraft.world.entity.player.Player;
import net.minecraft.world.item.BlockItem;
import net.minecraft.world.item.Item;
import net.minecraft.world.item.ItemStack;
import net.minecraft.world.item.alchemy.Potion;
import net.minecraft.world.item.alchemy.PotionContents;
import net.minecraft.world.item.component.DyedItemColor;
import net.minecraft.world.item.enchantment.EnchantmentHelper;
import net.minecraft.world.item.enchantment.Enchantments;
import net.minecraft.core.Holder;
import net.minecraft.core.component.DataComponents;
import net.minecraft.core.registries.Registries;
import net.minecraft.world.item.enchantment.Enchantment;
import net.minecraft.world.phys.Vec3;
import org.joml.Matrix3x2fStack;
import org.joml.Matrix4f;

import net.minecraft.server.packs.resources.Resource;
import net.minecraft.server.packs.resources.ResourceManager;

import com.google.gson.JsonElement;
import com.google.gson.JsonObject;
import com.google.gson.JsonParser;

import java.io.BufferedReader;
import java.util.Arrays;
import java.util.Optional;

import com.mojang.blaze3d.textures.GpuTextureView;
import com.mojang.blaze3d.vulkan.VulkanGpuTextureView;











public final class EspAccess {
    private EspAccess() {}

    public static final int HEADER = 17;










    public static final int STRIDE = 32;
    public static final int EQUIPMENT_SLOTS = 6;

    private static final int SLOT = 3;

    private static final int CARRIED = 10 + EQUIPMENT_SLOTS * SLOT;
    public static final int PLAYER = 1, LIVING = 2, ITEM = 4, HOSTILE = 8, SELF = 16,
        VISIBLE = 32, ENCHANTED = 64;

    public static final int ITEM_ATLAS = 0, BLOCK_ATLAS = 1;



    private static final EquipmentSlot[] EQUIPMENT = {
        EquipmentSlot.HEAD, EquipmentSlot.CHEST, EquipmentSlot.LEGS, EquipmentSlot.FEET,
        EquipmentSlot.MAINHAND, EquipmentSlot.OFFHAND
    };













    public static Object[] snapshot(double range, int initialCapacity, boolean sight) {
        Minecraft client = Minecraft.getInstance();
        if (client == null || !client.isSameThread()) return null;
        ClientLevel level = client.level;
        if (level == null || !(range > 0) || initialCapacity <= 0) return null;
        Camera camera = client.gameRenderer.mainCamera();
        if (camera == null || !camera.isInitialized()) return null;
        int capacity = Math.min(initialCapacity, 1024);
        float partialTick = client.getDeltaTracker().getGameTimeDeltaPartialTick(false);
        Vec3 eye = camera.position();
        Entity self = camera.entity();
        float[] cells = camera.getViewRotationProjectionMatrix(new Matrix4f()).get(new float[16]);
        double[] out = new double[HEADER + capacity * STRIDE];
        String[] names = new String[capacity];
        String[] displayNames = new String[capacity];
        for (int i = 0; i < 16; i++) out[1 + i] = cells[i];
        double furthest = range * range;



        Holder<Enchantment> guard = protection(level);
        int count = 0;
        for (Entity entity : level.entitiesForRendering()) {
            if (entity == null || entity.isRemoved() || GameAccess.npc(entity)) continue;
            Vec3 at = entity.getPosition(partialTick);
            double dx = at.x - eye.x, dy = at.y - eye.y, dz = at.z - eye.z;
            double squared = dx * dx + dy * dy + dz * dz;
            if (!(squared <= furthest)) continue;
            int flags = 0;
            if (entity instanceof Player) flags |= PLAYER;
            if (entity instanceof LivingEntity) flags |= LIVING;
            if (entity instanceof ItemEntity) flags |= ITEM;
            if (entity instanceof Enemy) flags |= HOSTILE;
            if (entity == self) flags |= SELF;




            if (!sight || !(self instanceof LivingEntity viewer)
                || viewer.hasLineOfSight(entity, ClipContext.Block.VISUAL,
                                         ClipContext.Fluid.NONE, entity.getEyeY()))
                flags |= VISIBLE;



            if (count == capacity) {
                capacity = Math.multiplyExact(capacity, 2);
                out = Arrays.copyOf(out, Math.addExact(HEADER, Math.multiplyExact(capacity, STRIDE)));
                names = Arrays.copyOf(names, capacity);
                displayNames = Arrays.copyOf(displayNames, capacity);
            }
            int base = HEADER + count * STRIDE;
            out[base] = dx;
            out[base + 1] = dy;
            out[base + 2] = dz;
            out[base + 3] = entity.getBbWidth();
            out[base + 4] = entity.getBbHeight();
            out[base + 5] = Math.sqrt(squared);
            out[base + 6] = flags;


            for (int field = 7; field < STRIDE; field++) out[base + field] = -1;
            if (entity instanceof LivingEntity living) {
                out[base + 7] = living.getHealth();
                out[base + 8] = living.getMaxHealth();
                out[base + 9] = living.getAbsorptionAmount();
                for (int slot = 0; slot < EQUIPMENT.length; slot++)
                    write(out, base + 10 + slot * SLOT, living.getItemBySlot(EQUIPMENT[slot]), guard);
            }


            if (entity instanceof ItemEntity dropped) {
                ItemStack stack = dropped.getItem();
                write(out, base + CARRIED, stack, null);



                out[base + CARRIED + 2] = potionId(stack);




                if (stack.hasFoil()) out[base + 6] = flags | ENCHANTED;
            }

            out[base + STRIDE - 1] = entity.getId();


            names[count] = entity instanceof Player player
                ? player.getGameProfile().name() : entity.getName().getString(64);


            displayNames[count] = entity.getDisplayName() == null
                ? null : entity.getDisplayName().getString(256);
            count++;
        }
        out[0] = count;
        return new Object[] {out, names, displayNames};
    }






    private static void write(double[] out, int at, ItemStack stack, Holder<Enchantment> guard) {
        if (stack == null || stack.isEmpty()) return;
        out[at] = BuiltInRegistries.ITEM.getId(stack.getItem());


        out[at + 1] = DyedItemColor.getOrDefault(stack, DyedItemColor.LEATHER_COLOR) & 0xFFFFFF;
        out[at + 2] = guard == null ? -1 : EnchantmentHelper.getItemEnchantmentLevel(guard, stack);
    }





    private static Holder<Enchantment> protection(ClientLevel level) {
        try {
            return level.registryAccess().lookupOrThrow(Registries.ENCHANTMENT)
                .getOrThrow(Enchantments.PROTECTION);
        } catch (RuntimeException unbound) {
            return null;
        }
    }




    private static int potionId(ItemStack stack) {
        PotionContents contents = stack.get(DataComponents.POTION_CONTENTS);
        if (contents == null) return -1;
        return contents.potion().map(held -> BuiltInRegistries.POTION.getId(held.value())).orElse(-1);
    }




    public static String potion(int potionId) {
        Potion potion = BuiltInRegistries.POTION.byId(potionId);
        if (potion == null) return null;
        Identifier key = BuiltInRegistries.POTION.getKey(potion);
        return key == null ? null : key.getPath();
    }





    public static String item(int itemId) {
        Item item = BuiltInRegistries.ITEM.byId(itemId);
        if (item == null) return null;
        Identifier key = BuiltInRegistries.ITEM.getKey(item);
        return key == null ? null : key.getPath();
    }





    public static int blockItem(String blockId) {
        Identifier key = blockId == null ? null : Identifier.tryParse(blockId);
        if (key == null) return -1;
        var block = BuiltInRegistries.BLOCK.getOptional(key).orElse(null);
        if (block == null) return -1;
        Item item = block.asItem();
        if (item == null || item == net.minecraft.world.item.Items.AIR) return -1;
        return BuiltInRegistries.ITEM.getId(item);
    }







    public static double[] sprite(String texture) {
        TextureAtlas atlas = itemAtlas();
        if (atlas == null || texture == null) return null;
        double[] out = new double[12];
        TextureAtlasSprite base = atlas.getSprite(Identifier.withDefaultNamespace("item/" + texture));
        if (base == null || base == atlas.missingSprite()) return out;
        write(out, 0, base);
        out[8] = 1;
        out[10] = ITEM_ATLAS;


        TextureAtlasSprite overlay =
            atlas.getSprite(Identifier.withDefaultNamespace("item/" + texture + "_overlay"));
        if (overlay != null && overlay != atlas.missingSprite()) {
            write(out, 4, overlay);
            out[9] = 1;
        }
        return out;
    }
















    public static double[] itemSprite(int itemId) {
        Item item = BuiltInRegistries.ITEM.byId(itemId);
        if (item == null) return null;
        Identifier key = BuiltInRegistries.ITEM.getKey(item);
        if (key == null) return null;
        double[] out = sprite(key.getPath());
        if (out == null || out[8] > 0) return out;
        if (borrowed(out, key)) return out;



        out[8] = 1;
        out[10] = ITEM_ATLAS;
        out[11] = 1;
        if (!(item instanceof BlockItem block)) return out;
        Minecraft client = Minecraft.getInstance();
        if (client == null) return out;
        try {
            TextureAtlasSprite particle = client.getModelManager().getBlockStateModelSet()
                .getParticleMaterial(block.getBlock().defaultBlockState()).sprite();
            if (particle == null) return out;



            write(out, 0, particle);
            out[10] = BLOCK_ATLAS;
        } catch (RuntimeException unavailable) {


        }
        return out;
    }








    private static boolean borrowed(double[] out, Identifier key) {
        String texture = modelTexture(Identifier.fromNamespaceAndPath(
            key.getNamespace(), "item/" + key.getPath()), 0);
        if (texture == null) return false;
        Identifier name = Identifier.tryParse(texture);
        if (name == null) return false;


        boolean blocks = name.getPath().startsWith("block/");
        TextureAtlas atlas = blocks ? blockAtlas() : itemAtlas();
        if (atlas == null) return false;
        TextureAtlasSprite base = atlas.getSprite(name);
        if (base == null || base == atlas.missingSprite()) return false;
        write(out, 0, base);
        out[8] = 1;
        out[10] = blocks ? BLOCK_ATLAS : ITEM_ATLAS;
        return true;
    }





    private static String modelTexture(Identifier model, int depth) {
        if (depth > 4) return null;
        Minecraft client = Minecraft.getInstance();
        if (client == null) return null;
        ResourceManager resources = client.getResourceManager();
        if (resources == null) return null;
        Identifier file = Identifier.fromNamespaceAndPath(
            model.getNamespace(), "models/" + model.getPath() + ".json");
        Optional<Resource> found = resources.getResource(file);
        if (found.isEmpty()) return null;
        JsonObject root;
        try (BufferedReader reader = found.get().openAsReader()) {
            JsonElement parsed = JsonParser.parseReader(reader);
            if (!parsed.isJsonObject()) return null;
            root = parsed.getAsJsonObject();
        } catch (Exception unreadable) {


            return null;
        }
        JsonObject textures = root.getAsJsonObject("textures");
        if (textures != null && textures.has("layer0")) {
            JsonElement layer = textures.get("layer0");


            if (layer.isJsonPrimitive() && !layer.getAsString().startsWith("#"))
                return layer.getAsString();
            return null;
        }
        JsonElement parent = root.get("parent");
        if (parent == null || !parent.isJsonPrimitive()) return null;
        Identifier next = Identifier.tryParse(parent.getAsString());
        return next == null ? null : modelTexture(next, depth + 1);
    }













    public static void icons(GuiRenderState state, int[] entities, int[] slots, float[] rects) {
        Minecraft client = Minecraft.getInstance();
        if (client == null || !client.isSameThread() || state == null) return;
        ClientLevel level = client.level;
        if (level == null || entities == null || slots == null || rects == null) return;
        if (slots.length < entities.length || rects.length < entities.length * 3) return;
        int scale = client.getWindow().getGuiScale();
        if (scale <= 0) scale = 1;
        GuiGraphicsExtractor graphics = new GuiGraphicsExtractor(client, state, 0, 0);
        for (int i = 0; i < entities.length; i++) {
            float x = rects[i * 3] / scale, y = rects[i * 3 + 1] / scale,
                size = rects[i * 3 + 2] / scale;
            if (!Float.isFinite(x) || !Float.isFinite(y) || !(size > 0)) continue;
            ItemStack stack;
            if (slots[i] == ITEM_ICON) {
                stack = itemStack(entities[i]);
            } else {
                Entity entity = level.getEntity(entities[i]);
                if (entity == null) continue;
                stack = held(entity, slots[i]);
            }
            if (stack == null || stack.isEmpty()) continue;


            Matrix3x2fStack pose = graphics.pose();
            pose.pushMatrix();
            pose.translate(x, y);
            pose.scale(size / 16.0f, size / 16.0f);
            graphics.item(stack, 0, 0);
            pose.popMatrix();
        }
    }




    private static final int ITEM_ICON = -2;
    private static ItemStack[] itemStacks = new ItemStack[0];



    private static ItemStack itemStack(int itemId) {
        if (itemId <= 0) return null;
        if (itemId >= itemStacks.length) itemStacks = Arrays.copyOf(itemStacks, Math.max(itemId + 1, itemStacks.length * 2));
        ItemStack stack = itemStacks[itemId];
        if (stack == null) {
            Item item = BuiltInRegistries.ITEM.byId(itemId);
            if (item == null) return null;
            stack = new ItemStack(item);
            itemStacks[itemId] = stack;
        }
        return stack;
    }


    private static ItemStack held(Entity entity, int slot) {
        if (slot < 0) return entity instanceof ItemEntity dropped ? dropped.getItem() : null;
        if (slot >= EQUIPMENT.length) return null;
        return entity instanceof LivingEntity living ? living.getItemBySlot(EQUIPMENT[slot]) : null;
    }

    private static void write(double[] out, int at, TextureAtlasSprite sprite) {
        out[at] = sprite.getU0();
        out[at + 1] = sprite.getV0();
        out[at + 2] = sprite.getU1();
        out[at + 3] = sprite.getV1();
    }





    public static long[] atlas() {
        return new long[] {handle(itemAtlas()), handle(blockAtlas())};
    }

    private static long handle(TextureAtlas atlas) {
        if (atlas == null) return 0;
        GpuTextureView view = atlas.getTextureView();
        if (!(view instanceof VulkanGpuTextureView vulkan) || view.isClosed()) return 0;
        return vulkan.vkImageView();
    }

    private static TextureAtlas itemAtlas() { return namedAtlas(AtlasIds.ITEMS); }
    private static TextureAtlas blockAtlas() { return namedAtlas(AtlasIds.BLOCKS); }



    private static TextureAtlas namedAtlas(Identifier id) {
        Minecraft client = Minecraft.getInstance();
        if (client == null || !client.isSameThread()) return null;
        try {
            return client.getAtlasManager().getAtlasOrThrow(id);
        } catch (RuntimeException missing) {
            return null;
        }
    }
}
