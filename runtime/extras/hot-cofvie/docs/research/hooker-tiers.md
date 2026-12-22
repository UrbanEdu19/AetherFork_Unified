# Hooker levels: what the game gives us (research, 2026-12-16)

Sources: the natives list `natives.1.0.2.1.json` (6,829 names), VISE's docs (`docs/re-deep/zones-pathfind-scripts-1.0.2.1.md`,
`law-peds-world`), VISE's ped catalogue (`plugins/vise-menu/src/ped_catalog_data.hpp`, 2,319 names) and this repo's code.
Nothing here was tried in the game.

## 1. Which area is the player in?

No reliable native. VISE's notes: the old `ZONE::` namespace has 0 natives in this build; the district, city and street names
(Vice, Keys, Gellhorn, ...) are not in the executable, they load from the game's files at runtime.

| Native | Hash | What is known | Status |
| --- | --- | --- | --- |
| `MAP::_GET_ALL_ZONES_OF_TYPE_AT_COORD` | 0x5741C9BD35C97D02 | (v3 pos, u32 zone-type hash, array out) -> void; gives the u32 hashes of the map zones of that type at the point | seen in VISE's docs only; the zone-type hashes and what the zone hashes are are unknown |
| `MAP::_SET_CURRENT_MAP_ZONE` / `_RESET_MINIMAP_CURRENT_ZONE` | 0x439336FF59A81362 / 0xA880E58B7A250B3F | set or reset the minimap's zone hash (default `WORLD` 0x9099ABE4); there is no matching getter in the list | seen in VISE's docs only |
| `MISC::_TRY_GET_LOCATION_ZONE_CATEGORY` / `_ZONE_FLAGS` / `_ZONE_DISPLAY_INFO` | 0xCD925ECB4523357F / 0x0272DACEE5EA99AD / 0xBA435D08165B8026 | (u32 zone hash, out u8) -> bool: a category byte per zone hash, whatever it means | seen in VISE's docs only |
| `PATH::GET_STREET_NAME_AT_COORD` | 0x4B3E1B3FD14BEF8D | (v3 pos, out u32 street hash, out u32 crossing hash): a street-name hash from the nearest road nodes (within 40 m); no table of the hashes' names | seen in VISE's docs only |
| `ENTITY::GET_ENTITY_POPULATION_TYPE`, `POPULATION::_FIND_AMBIENT_SPAWN_GROUP_AT_COORDS` | 0x492847A4521D779D / 0xE8A7CD184204D724 | names only | name only, a guess |
| `MISC::_GET_ENCLOSING_LOCATION`, `_FIND_SCRIPT_AREA_AT_COORDS` | 0xAB054F7E44472D20 / 0xD502D51366AA74F3 | names only | name only, a guess |

No wealth or population-class native by name (POPULATION:: has density and spawn-group natives, no wealth). Not used: the hooker
levels use named circles of our own (`hooker_areas` in the people data), filled from the game with `script street here <level>`.

## 2. Models (by name only: looks need the lead's look in the game)

The catalogue names read `a_<f|m>_<age y/m/x>_aa_<type>_<style>_<build>_<quality low/mid/high>_00`. Every one goes through the adult
check at load and is dropped when refused. All hashes are the catalogue's (checked by script against it). The first four of the
middle level are the street spots' as before.

- **cheap** (name words shabby, poorrural, trailerpark, townersstreet, genpop, quality low). Women: a_f_x_aa_genpopshabby_casual_mixed_low_00 0x1855814DDC316D73; genpoppoorrural_..._low_00 0x71AC77A32783D779, _01 0xA8C8F280C3E37979, _02 0x9EFD162BA8F1B7BD; trailerpark_mixed_mixed_low_00 0x1D63DA0DCFA98A51; trailerparkcity 0x5E5E9B0D7F28EAC6; townersstreet_casual 0x567A4C8DC191462D; genpopbasic 0xAC9A0A25B567AAB7; genpop_casual 0xB18C7DFA250214B5. Men: a_m_x_aa_genpopshabby_casual 0x26FC822C3A026846; genpopbasic 0x571CB5EC54825BA3; trailerpark 0x964E50D3F75B1144; trailerparkcity 0xA93C2854E630F77B; townersstreet_casual 0xB91AE03110098C9E; genpop_casual 0x09F52475B7518AE5; tourist_casual 0x7A6604249727B63F; activewear_casual 0x0323EA959DAF6D5C. Left out on purpose: the vagrant models (they are the street_service role), junkie, tweaker (not hooker looks), xxl builds.
- **street** (nightlife, tourist, beachpop). Women: nightlife_sexy 0x42F8BE656D5B90EA, localnightlife_sexy 0x8050969BEB47098F, sugarbaby_nightlife 0x46F6AEB31BF1C3B7, touristglamtwerk_sexy 0x8B01C97D337A33A0 (these four are the existing hooker role) + extras a_f_y_aa_tourist_sexy 0x8CFEEB080B4BD49E, touristbeachpop_sexy 0xF40449ACF1E3BEE4, localbeachpop_sexy 0xCC485E52964117DD, localnightlife_casual 0x307FDBB5E2D7B09B, nightlife_casual 0x462CA4008CE9CB29. Men: the four existing (nightlife_sexy 0x6BF4635CB7E301F1, localnightlife_sexy 0x8722B2CE665EBC7D, nightlife_casual 0xF404154F7CFDECAE, localnightlife_casual 0xB2E0D4CE7C575834) + a_m_y_aa_tourist_sexy 0xD9A837F1D496EC8B, touristbeachpop_sexy 0x72EAD4A78A790245, localbeachpop_sexy 0x885AFD55813398D7.
- **upscale** (touristglam, refined, bigshot, corporate, countryclub, quality high). Women: a_f_y_aa_touriststreetglamrefined 0x5937DFEB3631FAB4; touristglam_sexy 0xFBC6586561543E14; sugarbaby_beachpop_high 0x41E316B4BA5C867B; a_f_m_aa_corporate_formal_high 0x05FE32FB3876D61D; a_f_m_aa_touristhigh_high 0x7CA631FEDD1F9B70; a_f_x_aa_daywearcountryclubelegant_high 0x99639DB7E96597F0; daywearcountryclubcasual_high 0x33306C8F7A86F8F4. Men: a_m_m_aa_bigshot_nightlife_high 0x7059B405E39238C3; bigshot_beachpop_high 0x32EDCFD0174003E8; corporate_formal_high 0x37E46824DE0001A9; a_m_y_aa_touristglamrefined 0x65A0119E29FDFD3D; hypebeast_casual_high 0xE3A0F6A3A5986648; a_m_x_aa_daywearcountryclubelegant_high 0xC0234446BB032630; a_m_m_aa_touristhigh_high 0xFD8BE3600D59CC8B; a_m_y_aa_touristeuro_nightlife 0xA5899E852304550D. Not taken: swim-only models, and hypebeast women (that is Zoe's profile model).

The catalogue has no model named for a prostitute, so "hooker looks" come only from clothing words. The 9 models the adult check
is known to refuse are not among these; each is still checked at load.

## 3. Finding a place on foot near the player

Natives that exist: `PATH::GET_SAFE_COORD_FOR_PED` 0x75BE663549E37178 (v3, bool onGround, out v3 aligned 16, i32 flags -> bool; searches
the navmesh within 25 m), `PATH::_FIND_CLOSEST_NAVMESH_POINT` 0x46B2A15AF2D22DCF (v3, f32 radius, i32 flags -> v3, {0,0,0} on failure),
`PATH::GET_CLOSEST_ROAD` (9-cell trap), `GET_NTH_CLOSEST_VEHICLE_NODE*`, `_GET_POSITION_BY_SIDE_OF_ROAD_USING_HEADING`, `MISC::_GET_RANDOM_POINT_NEAR_COORDS`.
All are seen in VISE's docs only, none is called by this repo, and several have aligned out-pointers (`vmovaps`): not used.

Proven in this repo (called by shipped code): `ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS` + `PATH::IS_POINT_ON_ROAD` (Place.around:
points round the player, off the road), `snap_ground` and the made person's level / distance / interior check (Place.make), the core's
`GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD`, `ENTITY::IS_ENTITY_ON_SCREEN`, `ENTITY::GET_ENTITY_SPEED`, `CLOCK::GET_CLOCK_HOURS`. The dynamic hookers use only these.
`ENTITY::IS_ENTITY_IN_WATER` (0x53BB98DC221A3EDA) is called too, but only ever as a reason to remove (unproven).
