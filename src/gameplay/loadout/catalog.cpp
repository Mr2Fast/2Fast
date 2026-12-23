#include "catalog.hpp"

namespace fast::loadout::catalog {

static constexpr Entry weapon_table[] = {
    {"Bat", 0x9F870712u}, // weapon_melee_bat
    {"Baton", 0x42E64E68u}, // weapon_melee_baton
    {"Crowbar", 0x0365E128u}, // weapon_melee_crowbar
    {"Folding Knife", 0xDCB2C88Fu}, // weapon_melee_knife_folding
    {"Golf Club", 0x0B7318B4u}, // weapon_sports_golfclub
    {"Hammer", 0xEE655336u}, // weapon_melee_hammer
    {"Knife", 0xDB21AC8Cu}, // weapon_melee_knife
    {"Knuckles", 0xA219CC0Bu}, // weapon_melee_knuckle
    {"Machete", 0x28950C71u}, // weapon_melee_machete
    {"Pool Cue", 0x252AA32Cu}, // weapon_melee_poolcue
    {"Sledgehammer", 0xE5A93A13u}, // weapon_melee_sledgehammer
    {"Switchblade", 0x69F8257Cu}, // weapon_melee_knife_spring
    {"Tennis Racket", 0x359273ABu}, // weapon_sports_tennis_racket
    {".50 Pistol", 0xDF1F5308u}, // weapon_pistol_fiftycal
    {"Civilian Pistol", 0x809294A5u}, // weapon_pistol_civilian
    {"Civilian Revolver", 0xF1C1575Au}, // weapon_revolver_civilian
    {"Compact Revolver", 0x904E93C4u}, // weapon_revolver_compact
    {"Flare Gun", 0xBD241CA3u}, // weapon_special_flaregun
    {"Heavy Revolver", 0xDF7BBA8Cu}, // weapon_revolver_heavy
    {"Long Revolver", 0xA5DBC466u}, // weapon_revolver_long
    {"Magnum Revolver", 0x02D20B5Cu}, // weapon_revolver_magnum
    {"Military Pistol", 0xD5DC4865u}, // weapon_pistol_military
    {"Polymer Pistol", 0x63573CFAu}, // weapon_pistol_polymer
    {"Service Pistol", 0x62FDA717u}, // weapon_pistol_service
    {"Stun Gun", 0x4B741DB7u}, // weapon_special_stungun
    {"Tactical Pistol", 0x20BEE50Fu}, // weapon_pistol_tactical
    {"Assault SMG", 0x3841E9AEu}, // weapon_smg_assault
    {"Combat PDW", 0xE0C9BF6Cu}, // weapon_smg_combatpdw
    {"Compact SMG", 0x2600A487u}, // weapon_smg_compact
    {"Heavy SMG", 0xE0F3BAF0u}, // weapon_smg_heavy
    {"Machine Pistol", 0x1808B7E2u}, // weapon_smg_machine
    {"Micro SMG", 0x19849D5Cu}, // weapon_smg_micro
    {"Tactical SMG", 0x25C3E55Bu}, // weapon_smg_tactical
    {"Assault Shotgun", 0x69CBA836u}, // weapon_shotgun_assault
    {"Auto Shotgun", 0xC619B3F6u}, // weapon_shotgun_auto
    {"Combat Shotgun", 0x78FC1023u}, // weapon_shotgun_combat
    {"Double Barrel", 0x77710C3Eu}, // weapon_shotgun_double
    {"Pump Shotgun", 0x24690BAAu}, // weapon_shotgun_pumpaction
    {"Sawn-Off", 0x3D2B5E55u}, // weapon_shotgun_sbs
    {"Semi-Auto Shotgun", 0x6D9BB970u}, // weapon_shotgun_semiauto
    {"Assault Rifle", 0x77CB0C4Du}, // weapon_autorifle_assault
    {"Battle Rifle", 0x2DC278D6u}, // weapon_autorifle_battle
    {"Bullpup Rifle", 0x9FDF45FCu}, // weapon_autorifle_bullpup
    {"Carbine Rifle", 0x90B5D44Cu}, // weapon_autorifle_carbine
    {"Combat MG", 0x65DCF7A5u}, // weapon_heavy_combatmg
    {"GPMG", 0x13B12163u}, // weapon_heavy_gpmg
    {"Hunting Rifle", 0xDA6EA1DDu}, // weapon_tacrifle_hunting
    {"Marksman Rifle", 0x26CE0483u}, // weapon_tacrifle_marksman
    {"Special Carbine", 0x99099ECDu}, // weapon_autorifle_special
    {"Sporting Rifle", 0x1EF1556Bu}, // weapon_tacrifle_sporting
    {"Tactical Carbine", 0xABAAB924u}, // weapon_tacrifle_carbine
    {"Country Rifle", 0x785B75A9u}, // weapon_sniper_country
    {"Heavy Sniper", 0xA1AF081Fu}, // weapon_sniper_heavy
    {"Hunter Rifle", 0xFE6C6C73u}, // weapon_sniper_hunter
    {"Service Sniper", 0x681AF4EEu}, // weapon_sniper_service
    {"Compact Grenade Launcher", 0x75086B75u}, // weapon_launched_compactgl
    {"Grenade Launcher", 0xCCE1EA26u}, // weapon_launched_grenade
    {"RPG", 0x81F9D8A3u}, // weapon_launched_rpg
    {"Speargun", 0xC2053771u}, // weapon_launched_speargun
    {"Flashbang", 0x19CCE48Bu}, // weapon_thrown_flashbang
    {"Grenade", 0xE973717Cu}, // weapon_thrown_grenade
    {"Molotov", 0x7067E7A7u}, // weapon_thrown_molotov
    {"Sticky Bomb", 0xCF9294B8u}, // weapon_thrown_bomb
    {"Throwable", 0xA7AC1261u}, // weapon_thrown_item
    {"Basketball", 0x2CB4FDBEu}, // weapon_sports_basketball
    {"Binoculars", 0x39E0C0CDu}, // weapon_tool_binoculars
    {"Camera", 0xD0F2F2E7u}, // weapon_tool_camera
    {"Fishing Rod", 0xF71EAF88u}, // weapon_sports_fishingrod
    {"Flashlight", 0xE7085172u}, // weapon_tool_flashlight
    {"Flying Disc", 0x19B78236u}, // weapon_sports_flying_disc
    {"Football", 0x056AB8BDu}, // weapon_sports_american_football
    {"Fuel Can", 0x018F98F8u}, // weapon_tool_fuelcan
    {"Metal Detector", 0x0A79C7CCu}, // weapon_tool_detector
    {"Volleyball", 0xD5AC2328u}, // weapon_sports_volleyball
};

static constexpr Group weapon_group_table[] = {
    {"Melee", 0, 13},
    {"Sidearms", 13, 13},
    {"SMGs", 26, 7},
    {"Shotguns", 33, 7},
    {"Rifles", 40, 11},
    {"Snipers", 51, 4},
    {"Launched", 55, 4},
    {"Thrown", 59, 5},
    {"Tools", 64, 10},
};

static constexpr Entry item_table[] = {
    {"Adrenaline", 0x11B52F05u},
    {"Ammo Pack", 0xBFD0C5C4u},
    {"Explosives Pack", 0x083E46A4u},
    {"First Aid Kit", 0xD2801C3Fu},
    {"Pure Manifestick", 0x38586BE1u},
    {"Trauma Kit", 0x5D2BDB2Eu},
    {"Veterinary Pills", 0xA6D437AFu},
    {"Vitality Manifestick", 0x06210773u},
    {"CBD Soda", 0x40E3C482u},
    {"Cigar", 0xB01C5EE2u},
    {"Cigarette", 0xFFB8AD1Bu},
    {"Cigarettes", 0x3C9C3511u},
    {"Coke Baggie", 0x86C4F67Du},
    {"Driip Vape", 0xDBECA8C0u},
    {"Joint", 0xA1DE5A95u},
    {"Macizo Cigar", 0x2C9435B6u},
    {"Vape", 0xD8FFFDE9u},
    {"Angel-Os", 0x8C89F165u},
    {"Apple", 0xF7680B7Au},
    {"Bam\'s Buns", 0xEF98FD0Eu},
    {"Belial Hot Sauce", 0xA73AAF14u},
    {"Bocadillos Chips", 0x590FF684u},
    {"Candy Bar", 0xF196D11Cu},
    {"Candybox Milk Chocolate", 0x016F1802u},
    {"Cheese Pasta", 0x084E4017u},
    {"Chips", 0xC62E4529u},
    {"Chocolate", 0xFC90AFCDu},
    {"Empanada (#1)", 0x6DBAEA0Eu},
    {"Empanada (#2)", 0x835296DDu},
    {"Energy Bar (#1)", 0x71368DCFu},
    {"Energy Bar (#2)", 0x97F6C5F7u},
    {"Flaming O\'s Chili Chips", 0xC2AF49A0u},
    {"Fruit", 0xAEBD5B84u},
    {"Fuel Tank Protein Bar", 0x2BEDA44Au},
    {"Glazed Donut", 0xB8399391u},
    {"Granola Bar", 0x9ACF60DCu},
    {"Hors d\'Oeuvres", 0x9323DAC4u},
    {"Hot Dog", 0x342C6FB4u},
    {"Mac and Cheese", 0x5CFD3336u},
    {"Maize Balls", 0xF3B3957Bu},
    {"Meteorite Bar", 0x306775F6u},
    {"Muesli", 0x36E74621u},
    {"Pet Snack", 0xAAFF362Cu},
    {"Pet Snacks x10", 0x98C9086Du},
    {"Phat Chips", 0x1BFBEE46u},
    {"Protein Bar", 0x469217FCu},
    {"Quads Chips", 0xE4679774u},
    {"Sandwich (#1)", 0x368F81F6u},
    {"Sandwich (#2)", 0xB34B51F9u},
    {"Throb Protein Bar", 0xFB46C2FDu},
    {"Zombix", 0x2D06662Eu},
    {"Blitz Berry Smoothie", 0x24E8FFC5u},
    {"Blitz Green Smoothie", 0xB6332257u},
    {"Coffee (#1)", 0x08C43C79u},
    {"Coffee (#2)", 0x422829A1u},
    {"Coffee (#3)", 0x980A7E5Eu},
    {"Coffee (#4)", 0xBDB678BCu},
    {"Coffee (#5)", 0xEB2F2D22u},
    {"Coffee (#6)", 0xF6F998E4u},
    {"Coffee Grounds", 0xD36B5C2Bu},
    {"eCola Soda", 0x74D97430u},
    {"Energy Drink", 0x8657F47Fu},
    {"Fizzazz Soda", 0xAA685F49u},
    {"Mr Enigma Soda", 0x140FB29Au},
    {"Protein Shake (#1)", 0x24B65DFAu},
    {"Protein Shake (#2)", 0x559C7B9Fu},
    {"Rainé Water", 0x69BC5388u},
    {"Smoothie (#1)", 0x258B0101u},
    {"Smoothie (#2)", 0xA1874BB6u},
    {"Soda", 0x3324B79Cu},
    {"Soda Bottle", 0xC16EC68Au},
    {"Sprunk Fuel Soda", 0xF1141769u},
    {"Sprunk Soda", 0x3F9C09B6u},
    {"Water", 0x557E7E91u},
    {"Barracho 6-Pack", 0xE7DB948Fu},
    {"Barracho Beer", 0x9A004546u},
    {"Beer", 0x12D0B68Bu},
    {"Champagne (#1)", 0x2F757AA2u},
    {"Champagne (#2)", 0x507F402Du},
    {"Dreich Pilsner", 0xA3E67035u},
    {"La Nuit Étoilée Champagne", 0xDD0AC33Au},
    {"Lavazas 6-Pack", 0x1B91FBFBu},
    {"Lavazas Beer", 0xA8B4C17Au},
    {"Logger 6-Pack", 0xAEF4A2D2u},
    {"Logger Beer", 0x1B00D542u},
    {"Macbeth Whiskey", 0x2A91A3B2u},
    {"Patriot 6-Pack", 0x0C6E5DB4u},
    {"Patriot Beer", 0x367DE062u},
    {"Pindayho 6-Pack", 0x5377EBC6u},
    {"Pindayho Beer", 0x644970A6u},
    {"Pißwasser 6-Pack", 0xA97B9828u},
    {"Pißwasser Can", 0x6CE9804Cu},
    {"Pißwasser Pilsner", 0xF6267653u},
    {"Red: Crimson Harlot", 0x2E232A99u},
    {"Stronzo Beer", 0xBD76596Eu},
    {"Blackmail Data", 0x2F8097E5u},
    {"Cell Phone", 0x6FD2D455u},
    {"Credit Card", 0x8DB5310Bu},
    {"Data", 0x7572A56Fu},
    {"Diamond Chain", 0x42356B56u},
    {"Financial Data", 0x84443A8Fu},
    {"Gems", 0xB705AF17u},
    {"Personal Data", 0x11B6EA1Eu},
    {"Smart Phone", 0x84648FA4u},
    {"Treasure Set Lost Incan Gold", 0xB1BB2C33u},
    {"VIP Data", 0x8C3A2101u},
};

static constexpr Group item_group_table[] = {
    {"Medical & Buffs", 0, 8},
    {"Drugs & Smokes", 8, 9},
    {"Food & Snacks", 17, 34},
    {"Drinks & Energy", 51, 23},
    {"Alcohol", 74, 21},
    {"Valuables & Tech", 95, 11},
};

std::span<const Entry> weapons() noexcept
{
    return weapon_table;
}

std::span<const Group> weapon_groups() noexcept
{
    return weapon_group_table;
}

std::span<const Entry> items() noexcept
{
    return item_table;
}

std::span<const Group> item_groups() noexcept
{
    return item_group_table;
}

}
