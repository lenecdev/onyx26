package dev.onyx.bridge;

import dev.onyx.bridge.ChestStealerAccess;
import net.minecraft.SharedConstants;
import net.minecraft.server.Bootstrap;
import net.minecraft.core.component.DataComponents;
import net.minecraft.core.registries.BuiltInRegistries;
import net.minecraft.network.chat.Component;
import net.minecraft.world.entity.EntityEquipment;
import net.minecraft.world.entity.player.Inventory;
import net.minecraft.world.inventory.ChestMenu;
import net.minecraft.world.item.*;
import net.minecraft.world.item.component.ItemLore;
import java.util.List;

public class ChestStealerTest {
    static void check(boolean ok,String message) {if(!ok)throw new AssertionError(message);}
    public static void main(String[] args) throws Exception {
        SharedConstants.tryDetectVersion();Bootstrap.bootStrap();
        var lookup=net.minecraft.data.registries.VanillaRegistries.createLookup();
        for(var components:BuiltInRegistries.DATA_COMPONENT_INITIALIZERS.build(lookup))components.apply();
        BuiltInRegistries.ITEM.prepareTagReload(new net.minecraft.tags.TagLoader.LoadResult<>(net.minecraft.core.registries.Registries.ITEM,
            java.util.Map.of(net.minecraft.tags.ItemTags.SWORDS,List.of(Items.IRON_SWORD.builtInRegistryHolder(),Items.DIAMOND_SWORD.builtInRegistryHolder(),Items.NETHERITE_SWORD.builtInRegistryHolder())))).apply();
        check(ChestStealerAccess.csTitle(Component.translatable("container.chest"),false,3),"Vanilla chest");
        check(ChestStealerAccess.csTitle(Component.translatable("container.chestDouble"),false,6),"Double chest");
        check(ChestStealerAccess.csTitle(Component.translatable("container.enderchest"),true,3),"Ender chest");
        check(ChestStealerAccess.csTitle(Component.literal("Chest"),false,3),"Legacy title");
        for(String title:List.of("Shop","Select a game","Chest Shop","Chest ","Confirm purchase"))
            check(!ChestStealerAccess.csTitle(Component.literal(title),false,3),"Server GUI title: "+title);
        check(!ChestStealerAccess.csTitle(Component.translatable("container.chest").withColor(0xAA00FF),false,3),"Styled GUI title");
        check(!ChestStealerAccess.csTitle(Component.translatable("container.chest"),false,1),"GUI row count");
        check(!ChestStealerAccess.csTitle(Component.translatable("container.chestDouble"),true,6),"Invalid ender rows");
        for(Item item:List.of(Items.DIAMOND_SWORD,Items.GOLDEN_APPLE,Items.OAK_PLANKS,Items.ENDER_PEARL,Items.PAPER,Items.GLASS_PANE))
            check(!ChestStealerAccess.csButton(new ItemStack(item)),"Real item: "+item);
        var button=new ItemStack(Items.DIAMOND_SWORD);
        button.set(DataComponents.LORE,new ItemLore(List.of(Component.literal("Click to buy"))));
        check(ChestStealerAccess.csButton(button),"Lore button");
        button=new ItemStack(Items.PAPER);button.set(DataComponents.CUSTOM_NAME,Component.literal("Next page"));
        check(ChestStealerAccess.csButton(button),"Named navigation");
        button.set(DataComponents.CUSTOM_NAME,Component.literal("Нажмите чтобы купить"));
        check(ChestStealerAccess.csButton(button),"Russian action button");
        check(ChestStealerAccess.csButton(new ItemStack(Items.BARRIER)),"Barrier control");
        var renamed=new ItemStack(Items.DIAMOND_SWORD);renamed.set(DataComponents.CUSTOM_NAME,Component.literal("Excalibur"));
        check(!ChestStealerAccess.csButton(renamed),"Ordinary renamed loot");
        var bag=new Inventory(null,new EntityEquipment());
        var menu=ChestMenu.threeRows(1,bag);
        menu.getSlot(0).set(new ItemStack(Items.GOLDEN_APPLE,64));
        check(ChestStealerAccess.csContentsSafe(menu),"Real contents");
        check(ChestStealerAccess.csRoom(menu,new ItemStack(Items.GOLDEN_APPLE)),"Empty inventory room");
        for(int i=27;i<menu.slots.size();i++)menu.getSlot(i).set(new ItemStack(Items.STONE,64));
        check(!ChestStealerAccess.csRoom(menu,new ItemStack(Items.GOLDEN_APPLE)),"Full inventory");
        menu.getSlot(27).set(new ItemStack(Items.ENDER_PEARL,15));
        check(ChestStealerAccess.csRoom(menu,new ItemStack(Items.ENDER_PEARL,16)),"Partial sixteen-stack");
        menu.getSlot(27).set(new ItemStack(Items.ENDER_PEARL,16));
        check(!ChestStealerAccess.csRoom(menu,new ItemStack(Items.ENDER_PEARL)),"Full sixteen-stack");
        menu.getSlot(27).set(new ItemStack(Items.GOLDEN_APPLE,63));
        check(ChestStealerAccess.csRoom(menu,new ItemStack(Items.GOLDEN_APPLE)),"Merge room");
        var customApple=new ItemStack(Items.GOLDEN_APPLE);customApple.set(DataComponents.CUSTOM_NAME,Component.literal("Snack"));
        check(!ChestStealerAccess.csRoom(menu,customApple),"Different components never merge");
        menu.getSlot(26).set(button);
        check(!ChestStealerAccess.csContentsSafe(menu),"One GUI button rejects whole chest before any click");
        check(!ChestStealerAccess.csContentsSafe(ChestMenu.oneRow(2,bag)),"One-row GUI");
        var large=ChestMenu.sixRows(3,bag);large.getSlot(53).set(button);
        check(!ChestStealerAccess.csContentsSafe(large),"Last slot of double chest inspected");
        ChestStealerIntegrationTest.run();
        System.out.println("ChestStealer title, GUI, loot and inventory-capacity checks passed");
    }
}
