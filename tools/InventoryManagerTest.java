import dev.onyx.bridge.InventoryAccess;
import net.minecraft.SharedConstants;
import net.minecraft.server.Bootstrap;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.core.Holder;
import net.minecraft.core.component.DataComponents;
import net.minecraft.tags.ItemTags;
import net.minecraft.tags.TagKey;
import net.minecraft.world.item.*;
import net.minecraft.world.item.enchantment.*;
import java.util.*;

public class InventoryManagerTest {
    static double score(Item item,int category) {return InventoryAccess.imScores(new ItemStack(item))[category];}
    static void check(boolean condition,String message) {if(!condition)throw new AssertionError(message);}
    public static void main(String[] args) throws Exception {
        SharedConstants.tryDetectVersion();Bootstrap.bootStrap();
        var lookup=net.minecraft.data.registries.VanillaRegistries.createLookup();
        for(var components:BuiltInRegistries.DATA_COMPONENT_INITIALIZERS.build(lookup))components.apply();


        byte[] adapter=InventoryAccess.class.getResourceAsStream("InventoryAccess.class").readAllBytes();
        var isolated=new ClassLoader(InventoryAccess.class.getClassLoader()) {
            @Override protected synchronized Class<?> loadClass(String name,boolean resolve) throws ClassNotFoundException {
                if(name.startsWith("dev.onyx.bridge.InventoryAccess$"))throw new ClassNotFoundException(name);
                if(!name.equals("dev.onyx.bridge.InventoryAccess"))return super.loadClass(name,resolve);
                var type=findLoadedClass(name);
                if(type==null)type=defineClass(name,adapter,0,adapter.length);
                if(resolve)resolveClass(type);return type;
            }
        }.loadClass("dev.onyx.bridge.InventoryAccess");
        var isolatedScore=isolated.getMethod("imScores",ItemStack.class);
        for(Item armor:List.of(Items.LEATHER_HELMET,Items.IRON_CHESTPLATE,Items.DIAMOND_LEGGINGS,Items.NETHERITE_BOOTS)) {
            var scored=(double[])isolatedScore.invoke(null,new ItemStack(armor));
            check(scored[23]+scored[24]+scored[25]+scored[26]>0,"Armor ranks with only the shipped adapter: "+armor);
        }

        Map<TagKey<Item>,List<Holder<Item>>> tags=new HashMap<>();
        tags.put(ItemTags.SWORDS,List.of(Items.STONE_SWORD.builtInRegistryHolder(),Items.IRON_SWORD.builtInRegistryHolder(),Items.DIAMOND_SWORD.builtInRegistryHolder(),Items.NETHERITE_SWORD.builtInRegistryHolder()));
        tags.put(ItemTags.PICKAXES,List.of(Items.GOLDEN_PICKAXE.builtInRegistryHolder(),Items.IRON_PICKAXE.builtInRegistryHolder(),Items.DIAMOND_PICKAXE.builtInRegistryHolder()));
        tags.put(ItemTags.AXES,List.of(Items.DIAMOND_AXE.builtInRegistryHolder()));
        tags.put(ItemTags.SPEARS,List.of(Items.DIAMOND_SPEAR.builtInRegistryHolder()));
        BuiltInRegistries.ITEM.prepareTagReload(new net.minecraft.tags.TagLoader.LoadResult<>(net.minecraft.core.registries.Registries.ITEM,tags)).apply();
        check(score(Items.DIAMOND_SWORD,2)>score(Items.IRON_SWORD,2),"Sword material ranking");
        check(score(Items.NETHERITE_SWORD,2)>score(Items.DIAMOND_SWORD,2),"Netherite sword ranking");
        check(score(Items.DIAMOND_AXE,3)>0 && score(Items.DIAMOND_PICKAXE,4)>0,"Tools classified");
        check(score(Items.DIAMOND_SPEAR,21)>0 && score(Items.DIAMOND_SPEAR,19)>0,"Spear weapon preset");
        check(score(Items.DIAMOND_CHESTPLATE,24)>score(Items.IRON_CHESTPLATE,24),"Armor protection ranking");
        check(score(Items.ELYTRA,24)==0,"Elytra does not masquerade as armor");
        var damaged=new ItemStack(Items.DIAMOND_SWORD);damaged.setDamageValue(1000);
        check(score(Items.DIAMOND_SWORD,2)>InventoryAccess.imScores(damaged)[2],"Durability tie-break");
        var enchanted=new ItemStack(Items.IRON_SWORD);

        var sharp=Holder.Reference.<Enchantment>createStandAlone(new net.minecraft.core.HolderOwner<Enchantment>() {},Enchantments.SHARPNESS);
        var ench=new ItemEnchantments.Mutable(ItemEnchantments.EMPTY);ench.set(sharp,5);
        enchanted.set(DataComponents.ENCHANTMENTS,ench.toImmutable());
        check(InventoryAccess.imScores(enchanted)[2]>score(Items.DIAMOND_SWORD,2),"Sharpness upgrades lower tier weapon");
        var stoneSharp=new ItemStack(Items.STONE_SWORD);var sharpOne=new ItemEnchantments.Mutable(ItemEnchantments.EMPTY);sharpOne.set(sharp,1);
        stoneSharp.set(DataComponents.ENCHANTMENTS,sharpOne.toImmutable());
        var ironUsed=new ItemStack(Items.IRON_SWORD);ironUsed.setDamageValue(50);
        check(InventoryAccess.imScores(ironUsed)[2]>InventoryAccess.imScores(stoneSharp)[2],"Base damage breaks effective damage tie: iron over stone Sharpness I");
        for(Item item:List.of(Items.BOW,Items.CROSSBOW,Items.TRIDENT,Items.MACE,Items.SHIELD,Items.FISHING_ROD,Items.SHEARS))
            check(Arrays.stream(InventoryAccess.imScores(new ItemStack(item))).sum()>1,"Preset missing: "+item);
        check(score(Items.ENCHANTED_GOLDEN_APPLE,8)>score(Items.GOLDEN_APPLE,8),"Enchanted apples preferred");
        for(Item ice:List.of(Items.ICE,Items.PACKED_ICE,Items.BLUE_ICE))
            check(InventoryAccess.imScores(new ItemStack(ice,1))[9]>InventoryAccess.imScores(new ItemStack(Items.STONE,64))[9],"Ice wins block selection: "+ice);
        var compass=new ItemStack(Items.COMPASS);
        for(String host:List.of("hypixel.net","MC.HYPIXEL.NET:25565","alpha.hypixel.net"))
            check(InventoryAccess.imCompassProtected(compass,host),"Hypixel compass protected: "+host);
        check(!InventoryAccess.imCompassProtected(compass,"hypixel.net.example.org"),"Unrelated hostname");
        check(!InventoryAccess.imCompassProtected(compass,"localhost"),"Compass elsewhere obeys whitelist");
        check(!InventoryAccess.imCompassProtected(new ItemStack(Items.STONE),"hypixel.net"),"Other items still filter");
        var blocks=new ItemStack(Items.OAK_PLANKS,64);
        check(InventoryAccess.imScores(blocks)[9]==64 && score(Items.STONE,9)>0,"Full block stack preset");
        for(Item item:List.of(Items.OAK_SAPLING,Items.OAK_SIGN,Items.MOSS_CARPET,Items.OAK_SLAB,Items.OAK_STAIRS,Items.OAK_FENCE,Items.TORCH))
            check(score(item,9)==0,"Non-full block entered scaffold preset: "+item);
        check(score(Items.BLUE_EGG,22)>0 && score(Items.BROWN_EGG,22)>0,"All egg variants");
        check(InventoryAccess.imScores(ItemStack.EMPTY)[27]==0,"Empty slot");
        var apples=new ItemStack(Items.GOLDEN_APPLE,55);
        var extraApples=new ItemStack(Items.GOLDEN_APPLE,20);
        check(InventoryAccess.imMergeAmount(extraApples,apples,64)==9,"Apple overflow must return to source");
        var pearls=new ItemStack(Items.ENDER_PEARL,15);
        check(InventoryAccess.imMergeAmount(new ItemStack(Items.ENDER_PEARL,2),pearls,16)==1,"Pearl stack limit");
        var named=extraApples.copy();named.set(DataComponents.CUSTOM_NAME,net.minecraft.network.chat.Component.literal("Special"));
        check(InventoryAccess.imMergeAmount(named,apples,64)==0,"Different components must not merge");
        check(InventoryAccess.imMergeAmount(new ItemStack(Items.ENCHANTED_GOLDEN_APPLE),apples,64)==0,"Different items must not merge");
        check(InventoryAccess.imMergeAmount(extraApples,new ItemStack(Items.GOLDEN_APPLE,64),64)==0,"Full destination");
        var groups=InventoryAccess.imStackGroups(new ItemStack[]{apples,extraApples,named,pearls,ItemStack.EMPTY,new ItemStack(Items.DIAMOND_SWORD)});
        check(groups[0]>0 && groups[0]==groups[1] && groups[2]!=groups[0] && groups[3]!=groups[0]
            && groups[4]==0 && groups[5]==0,"Component-aware stack groups");
        check(!InventoryAccess.imMerge(9,36),"Closed inventory must not merge");
        check(InventoryAccess.imSnapshot()==null,"No inventory open must be inert");
        check(!InventoryAccess.imMove(9,36),"No screen must not click");
        check(dev.onyx.bridge.InventoryIcons.render(null,null)==0,"GUI icon renderer inert without a client");
        var rows=(String[])InventoryAccess.imCatalogue();
        check(rows.length>1000 && Arrays.stream(rows).anyMatch(v->v.contains("\tminecraft:diamond_sword\t")),"Complete item catalogue");
        check(InventoryAccess.imCloseAllowed(null),"Close guard inert outside inventory");
        try(var in=ClassLoader.getSystemResourceAsStream("net/minecraft/client/gui/screens/inventory/AbstractContainerScreen.class")) {
            var transformed=dev.onyx.bridge.NativeBridge.transform(in.readAllBytes());
            var cf=java.lang.classfile.ClassFile.of(java.lang.classfile.ClassFile.ClassHierarchyResolverOption.of(
                java.lang.classfile.ClassHierarchyResolver.ofResourceParsing(ClassLoader.getSystemClassLoader())));
            check(cf.verify(transformed).isEmpty(),"Inventory close guard bytecode verifies");
            boolean found=false;
            for(var method:cf.parse(transformed).methods())if(method.methodName().equalsString("onClose"))
                for(var ins:method.code().orElseThrow())if(ins instanceof java.lang.classfile.instruction.InvokeInstruction call
                    && call.name().equalsString("imCloseAllowed"))found=true;
            check(found,"Close prevention wired into inventory screen");
        }
        System.out.println("PASS: real Minecraft item ranking, enchants, durability, presets, stack compatibility, limits and closed-screen guard");
    }
}
