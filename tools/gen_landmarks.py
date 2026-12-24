# Generates src/gameplay/travel/landmarks.hpp: the place catalogue behind the
# teleport page. Curated from the unpacked game map marker dataset (16k+ named
# points with x/y/z). Only coordinates and in-game point names are taken; each
# category is de-duplicated, name-sorted and capped so menu cycling stays sane.
import json
import re

JSON_PATH = r"D:\AI\GTA6 Development\Menus6\CptnTrainer-main\CptnTrainer-main\CptnTrainer-src\Trainer src\teleport-position\All Markers In Game Position.json"
OUT_PATH = r"src\gameplay\travel\landmarks.hpp"

# Hand-picked landmarks (original list preserved with tuned fallback heights).
BASE_LANDMARKS = [
    ("Vice City Coast", -1102.213, 789.837, 5.5),
    ("Eastern Metro", -488.0, 1252.0, 6.5),
    ("Urban Overpass", -1335.05, 628.4, 28.0),
    ("Vice City North", -1056.0, 1340.0, 6.5),
    ("Vice City South", -1745.37, -1799.07, 6.0),
    ("East Bay", 123.02, -1631.72, 15.0),
    ("Downtown Tower", -16.9, -905.0, 185.0),
    ("West Central", -3864.0, 761.0, 6.5),
    ("Vice Keys", -2275.58, -5708.98, 4.33),
    ("Vice Keys North", -2307.0, -5498.0, 10.0),
    ("Keys Waterfront", -998.343, -5725.017, 4.0),
    ("South Coast", -3066.57, -3686.25, 2.28),
    ("Southern Beach", -2990.5, -4120.8, 4.0),
    ("Grassrivers", -4495.0, -3739.0, 6.5),
    ("Ambrosia", -3028.18, 3960.15, 30.0),
    ("NW Highlands", -5366.2, 3482.3, 68.0),
    ("Port Gellhorn", -6373.7, 3844.0, 17.5),
    ("Mount Kalaga", -2868.0, 6081.0, 156.0),
]

# (display label, matcher, cap). Matcher: exact category name or prefix ending '*'.
CATEGORY_RULES = [
    ("Landmarks", ["native_waink_landmarks", "native_waink_curiosities"], 32),
    ("Gun stores", ["native_gun_stores"], 30),
    ("Food and drink", ["native_region_bars", "native_region_cafes_takeout", "native_region_food_kiosks",
                        "native_region_juice_bars", "native_region_street_food", "native_region_fast_food"], 40),
    ("Shops and services", ["native_shops", "native_hair_beauty", "native_region_convenience_stores",
                            "native_region_liquor_stores", "native_region_pawn_shops", "native_region_payday_loans",
                            "native_mod_shops", "native_pay_n_spray", "garages", "purchasable_garages",
                            "native_region_car_washes"], 40),
    ("Sport and stunts", ["native_region_gyms", "native_world_basketball_hoops", "native_world_pool_tables",
                          "native_golf_courses", "native_minigolf_venues", "native_stunt_jumps", "native_base_jumps",
                          "native_knife_flights", "native_under_bridges", "native_fishing_hotspots",
                          "native_region_shooting_ranges", "native_world_arcade_machines",
                          "native_racing_venue_ambrosia_raceway", "native_racing_venue_gellhorn_raceway",
                          "native_racing_venue_hamlet_boone_speedway", "native_racing_venue_thrillbilly_mud_club",
                          "racing_challenges", "racing_introductions", "top_fun_drones", "animal_crackers",
                          "hit_n_run_vc"], 80),
    ("Collectibles", ["collectible_cards*", "native_meteorites", "native_cocaine_flamingos", "native_doubloons",
                      "native_1010_murals", "native_ahol_street_art", "native_reading_collectibles",
                      "native_style_magazines", "native_tattoo_magazines", "native_luxury_watches",
                      "native_meditations", "native_underwater_discoveries", "native_unique_playlists",
                      "native_kentons_treasures", "native_book_swaps", "native_wyman_cars"], 80),
    ("Money spots", ["native_world_atms", "native_region_banks", "big_banks", "native_high_end_jewelry_stores",
                     "native_jewelry_stores_unclassified", "native_low_end_jewelry_stores", "native_keypad_safes",
                     "atm_towables", "contacts"], 60),
    ("Travel", ["ferry_terminals", "train_stations", "gas_stations", "native_region_electric_chargers",
                "native_world_bus_stops"], 50),
    ("Unique spots", ["standout_vehicles", "randy_vehicles", "moises_vehicles", "moses_vehicles",
                      "rental_vehicles"], 53),
    ("Easter eggs", ["easter_eggs*"], 30),
    ("Operations", ["criminals", "native_operation_*"], 40),
    ("Style", ["native_classified_casual_street", "native_classified_footwear", "native_classified_souvenir_swimwear",
               "native_classified_sportswear", "native_region_electronics", "native_region_formal",
               "native_region_souvenir_swimwear", "native_region_thrift", "native_tattoos"], 40),
]


def clean_name(raw):
    if not raw:
        return ""
    name = re.sub(r"\s+", " ", str(raw)).strip()
    return name[:60]


def matches(category, group, rule):
    if rule.endswith("*"):
        prefix = rule[:-1]
        return category.startswith(prefix) or group.startswith(prefix)
    return category == rule or group == rule


def pretty_key(key):
    parts = key.split("_")
    if parts and parts[0] == "waink":
        parts = parts[1:]
    words = [w for w in parts if w]
    if not words or any(len(w) > 12 or not w.isalpha() for w in words):
        return ""
    return " ".join(w.capitalize() for w in words)


def main():
    data = json.load(open(JSON_PATH, encoding="utf-8"))
    markers = data["markers"]

    entries = []  # (label, name, x, y, z)
    for name, x, y, z in BASE_LANDMARKS:
        entries.append(("Landmarks", name, x, y, z))

    hit_counts = {}
    for label, rules, _cap in CATEGORY_RULES:
        for marker in markers:
            cat = marker.get("category", "")
            grp = marker.get("group", "")
            if not any(matches(cat, grp, rule) for rule in rules):
                continue
            hit_counts[(grp, cat)] = hit_counts.get((grp, cat), 0) + 1
            name = clean_name(marker.get("name", ""))
            if cat.startswith("native_waink_"):
                name = pretty_key(str(marker.get("key", ""))) or name
            if not name:
                continue
            x = float(marker.get("x", 0.0))
            y = float(marker.get("y", 0.0))
            z = float(marker.get("z", 0.0)) or 2.0
            entries.append((label, name, x, y, z))

    # Group, de-duplicate per category (case-insensitive), sort by name, apply caps.
    grouped = {}
    for label in [r[0] for r in CATEGORY_RULES]:
        grouped[label] = []
    # Keep the hand-picked base entries first for Landmarks, then generated.
    for label, name, x, y, z in entries:
        seen = {e[0].lower() for e in grouped[label]}
        if name.lower() in seen:
            continue
        grouped[label].append((name, x, y, z))
    for label, (_rules, cap) in ((r[0], (r[1], r[2])) for r in CATEGORY_RULES):
        items = sorted(grouped[label], key=lambda e: e[0].lower())[:cap]
        grouped[label] = items

    # Flatten.
    flat = []
    categories = []
    for label, _rules, _cap in CATEGORY_RULES:
        first = len(flat)
        for name, x, y, z in grouped[label]:
            flat.append((label, name, x, y, z))
        categories.append((label, first, len(grouped[label])))

    def cstr(text):
        return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'

    lines = []
    lines.append("#pragma once")
    lines.append("")
    lines.append("// Place catalogue for the teleport page. Curated from the unpacked game map:")
    lines.append("// coordinates are game units; names are in-game point names. Regenerate with")
    lines.append("// tools/gen_landmarks.py after changing the source dataset.")
    lines.append("#include <array>")
    lines.append("#include <string_view>")
    lines.append("")
    lines.append("namespace fast {")
    lines.append("")
    lines.append("struct Landmark {")
    lines.append("    std::string_view name;")
    lines.append("    float x;")
    lines.append("    float y;")
    lines.append("    float fallback_z;")
    lines.append("};")
    lines.append("")
    lines.append("struct PlaceCategory {")
    lines.append("    std::string_view name;")
    lines.append("    unsigned first;")
    lines.append("    unsigned count;")
    lines.append("};")
    lines.append("")
    lines.append(f"inline constexpr std::array<Landmark, {len(flat)}> landmarks{{{{")
    for _label, name, x, y, z in flat:
        lines.append(f"    {{ {cstr(name)}, {x}f, {y}f, {z}f }},")
    lines.append("}};")
    lines.append("")
    lines.append(f"inline constexpr std::array<PlaceCategory, {len(categories)}> place_categories{{{{")
    for label, first, count in categories:
        lines.append(f"    {{ {cstr(label)}, {first}u, {count}u }},")
    lines.append("}};")
    lines.append("")
    lines.append("} // namespace fast")
    lines.append("")

    with open(OUT_PATH, "w", encoding="utf-8", newline="\n") as out:
        out.write("\n".join(lines))
    print(f"wrote {OUT_PATH}: {len(flat)} places, {len(categories)} categories")
    print("  source hits (pre-dedup):")
    for (grp, cat), n in sorted(hit_counts.items()):
        print(f"    {grp}/{cat}: {n}")
    for label, first, count in categories:
        print(f"  {label}: {count} (first {first})")


if __name__ == "__main__":
    main()