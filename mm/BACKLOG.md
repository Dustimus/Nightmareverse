# MM side: left for later

The things put off so they aren't lost (the user, 2026-12-03: "keep track of everything that's not
being changed over right away"). Add to it whenever something is left for later; strike it out (or
delete it) once it's in. The details for each are in `README.md` under the section named.

## Termina Field (converted 2026-12-03, README "Termina Field")

- **Its actors not ported yet** (MM id, name, how many in the field):
  - **Enemies:**
    (none left in the field: all ported).
  - **Scenery:** (none left in the field: all ported).
  - **Soft soil (Obj_Bean / Obj_Swprize, ported):** watering with MM's spring water (Obj_Aqua, poured
    from a bottle: the item, the springs and the actor aren't in), the only water in the field, which
    MM keeps dry; until then its sprouts can't grow into lifts. The prize handshake (the soil's unk_1E4,
    from 1) that nothing in MM's code was found to start, so Obj_Swprize never pays out: find what does.
  - **Bg_Breakwall (ported for the field's mountain and the Post Office's cap and curtain):** its other
    types, whose objects and places aren't in yet (the ranch house's day-2 wall, Snowhead's, Great Bay's
    sky and storm, the Deku Palace's, Ikana's, the pirates', the swamp's wooden step). The field's
    mountain backdrop wasn't picked out in a screenshot (the field's camera on arrival made it hard).
  - **Ice blocks (Obj_Ice_Poly, ported):** melting with MM's hot spring water (Obj_Aqua, not ported);
    the Mountain Smithy's block. Link freezing on touching one is untested.
  - **Horse fences (Bg_Umajump, ported):** type 2's Romani Ranch cutscene of first seeing Epona (the
    ranch and its En_Horse aren't in); the ranch's and Milk Road's fence types are ported but untried.
  - **Trees (En_Wood02, ported):** the man up the field's special tree (MM's En_Ani, not ported); the item drops (none of the field's 3 trees has one) are untested.
  - **Invisible rupees, Gossip Stones, the song wall (ported):** the stones' fairies and the grotto
    puzzle for MM's songs (Healing, Sonata of Awakening, New Wave Bossa Nova, Goron Lullaby: not on the
    ocarina yet, so only Epona's and Storms work); MM's motion blur and the N64's spoken word when a
    stone's played for; the grotto stones' colours kept only while loaded (MM keeps them across the
    grotto, in the actor's statics: check); the Mask of Truth hint (needs the mask: untested here).
  - **Things to find:** Obj_Moon_Stone (the Moon's Tear), En_Scopecoin, En_Scopecrow, En_Scopenuts and En_Sth2
    (what the Observatory's telescope shows), and Dm_Stk (the field's is the Skull Kid seen through
    the telescope, on the clock tower; MM's 2100-line cutscene actor, for its other scenes too): with
    the Observatory.
  - **The Guay ring, Kamaro (ported):** both wait on MM's songs (the Sonata, Goron Lullaby, New Wave
    Bossa Nova; the Song of Healing for Kamaro's lesson and mask). Kamaro's music is on the sub player
    (MM: the main one). Kamaro waiting for midnight (from 18:00) is untested.
  - **Tatl's hints (ported):** the south box's cutscene ends with MM's CS_CMD_DESTINATION into the
    field's flashback layer (Skull Kid with the fairies, Dm_Stk), which the cutscene player doesn't do
    yet; the C-Up spot over the frozen path north wasn't reached in a test.
  - **Obj_Sound (ported):** its BGM type's per-channel fading (MM's Audio_SetObjSoundProperties) and
    the Observatory's handling; the minigame fanfare type.
  - **Left:** En_Test4 (the three-day events actor; its rain and stars
    are already done another way, z_nv_mm_weather.c and z_nv_mm_sky.c).
- **The grottos' own actors** (KAKUSIANA's rooms; the holes and the generic chest are in; Obj_Comb,
  En_Bee, En_Cow, En_Ms, Obj_Kibako2, En_Sw ported: the Gold Skulltula's token (MM's En_Si: a gold
  one shrinks away and leaves nothing), a Goron's pound hitting a Skulltula (MM's playerImpact; no
  helper yet), the light arrow's rays (En_Clear_Tag), MM's day-dependent Skulltula paths, a gold one
  from a hive or crate untried; other OoT player checks on get-item ids may collide with MM's (two fixed: 0x35, 0x7C); the Swamp Spider House's hive
  week event is set but untried; the big-fairy drop isn't kept): En_Test5 (spring water), En_St
  (the big Skulltulas), En_Karebaba / En_Dekubaba / Boss_05 (Deku Babas, the Bio Deku Babas),
  Obj_Bombiwa, En_Dodongo, En_Mkk (Boes), En_Scopenuts (the heart-piece scrub),
  En_Peehat, En_Water_Effect.
- **The hidden grotto holes** (bombed open, Door_Ana type 0x200): ported, not tried yet.
- **Its exits to the regions** (the swamp, the mountains, the bay, Milk Road and the ranch, Ikana,
  the Observatory) go back to the field with "The rest of Termina isn't built yet" until each
  region is converted.
- **The storm on its cutscene layers:** the field's room lets the storm in on two of its other
  layers (MM's room headers 4 and 5), not on its normal one. `mm_scene.storm_rooms` reads only the
  main room header, so a layer's own storm flag is lost. Not visible until those layers' cutscenes
  are played.
- `mm_rom.CLOCK_TOWN` now holds Termina Field too: rename it (`SCENES`) when the next region comes.

- **The rocks' leftovers** (README "The field's rocks"): the bugs under a rock (MM's En_Insect, as for
  the grass), a cliff rock's cutscene (none in the field has one), object_ishi's rock (MM: the swamp
  spider house), a silver boulder not tried (Goron Link lifting it).

- **The enemies' shared leftovers** (README "MM's enemies"): Tatl's hints on them (MM's hintId); the
  elemental arrows, ice and electric damage not tried on a Leever yet (no fire/ice arrows in the test
  save); OoT's toucher effects on Link (MM's enemies' hit effects read as OoT's).

- **The Chuchus' leftovers** (README "MM's enemies"): a blue one's ice block when frozen (MM's
  Obj_Iceblock: it goes back to oozing, MM's own path when the block can't be made; the field has no
  blue ones), the light arrow's rays on one (MM's En_Clear_Tag), MM's PLAYER_STATE3_100 leaving Link out
  of its pushing (always pushes him here).

- **The Eenos' leftovers** (README "MM's enemies"): the light arrow's rays on one (MM's En_Clear_Tag);
  the split ones' melting and coming back together not tried yet (no fire arrows in the test save; 30
  seconds left alone).

- **The Blue Bubbles' leftovers** (README "MM's enemies"): **its curse** (MM's jinx: a bite while it's
  lit sets gSaveContext.jinxTimer to 1200, and for that minute Link can't use his sword, the B button
  shown dimmed; OoT has nothing like it: it needs a timer and player/interface hooks); the light arrow's
  rays (En_Clear_Tag).

- **The Deku Babas' leftovers** (README "MM's enemies"): the light arrow's rays on one (En_Clear_Tag);
  Tatl's hint; its head cut off (slashed while it stands stunned after a lunge) not tried yet.

- **The Dodongos' leftovers** (README "MM's enemies"): the light arrow's rays on one (En_Clear_Tag);
  Tatl's hint; eating a bomb not tried yet; the breath fire is the actor's own copy of MM's
  EffectSsDFire (a shared MM effect would serve other MM fire-breathers).

- **The Real Bombchus' leftovers** (README "MM's enemies"): MM's PLAYER_STATE3_100 (Deku Link hidden in a
  Deku flower: it loses him; no Deku Link yet); Tatl's hint; bouncing off the shield, nuts and the
  hookshot not tried yet.

- **The Bad Bats' leftovers** (README "MM's enemies"): the graveyard's second-day group (room -1 and its
  switch flag once all are dead: no graveyard yet); MM's light rays (En_Clear_Tag) on a light-arrow kill;
  Tatl's hint; whether OoT's lower camera keeps the field tree's pair up there too long (MM's own
  culling, kept as is); arrows, nuts and the barrier not tried yet.

- **Takkuri's leftovers** (README "MM's enemies"): the Curiosity Shop selling back what it stole (MM's
  stolenItems is saved, ready for it); the gate guards' lines about a stolen sword; Razor and Gilded
  Swords (none yet: it only knows OoT's Kokiri Sword and MM's Great Fairy's Sword; a Master Sword or
  Giant's Knife on B is left alone); MM's large light rays on light arrows; Tatl's hint; the sword theft
  and the Song of Time giving things back not tried yet.

## The sky and weather

- **The sky's rotation:** OoT's own still turns it; MM's speed and direction aren't ported.
- **The sun** is OoT's, which is drawn the same way as MM's (same textures, same colour formula).
  MM's sun scale and alpha values (sSunScale, sSunPrimAlpha) aren't compared yet; only check if it
  looks off.
- **The other regions' weather:** the snow in the mountains (Snowhead's scenes turn the storm off
  on their first layer; MM's Environment_GetStormState), Romani Ranch's own rain rule (SCENE_OMOYA),
  Great Bay and Ikana's own.
- **The rain only in Clock Town:** MM's own data; Termina Field stays dry (and gray) on day 2.
  Checked, not a gap: noted so nobody "fixes" it.

## The moon

- **The falling moon:** its crash (the cutscene, fire balls, debris, the fire ring), the
  earthquakes on the final day (the gate guards' head turns wait on them), the Moon's Tear.

## Elsewhere

Each of these README sections ends with its own "Not yet" / "Left out" lines (smaller things in
the systems already built): Saving, The 3-day clock, Exits, Actors group 1, Saved pickups, The moon,
the carpenters, MM's text, the gate guards, the Bombers, Guru-Guru, the jugglers, the bank, the
dogs, the Bombers' game, the Bomb Shop lady and Sakon, the Treasure Chest Shop, the Swordsman's
School, MM's cutscene cameras, MM's audio (Kamaro's and the shops' music), MM's sky, MM's weather,
MM's scene layers, MM's own props, Clock Town's scenery, the Postman, Anju and her family, the
Goron at the inn, the inn's props, MM's pause pages (MM's items on C buttons), wearing MM's masks,
the forms (Deku, Goron, Zora, the Fierce Deity) and Deku Link's moves.

From the decisions list: the Razor and Gilded Swords (task left from 2026-11-24), the gear page's
title, the Great Fairy's Sword's own damage, the Double Helix's damage, MM's boss rooms.

## MM's bottle contents (asked for 2026-12-05, not yet)

The user, 2026-12-05: add the spring water and MM's other bottle contents, "and it would be kind of
fun to have that also work on the Ocarina ones".
- **Spring water and hot spring water** (MM's ITEM_SPRING_WATER / ITEM_HOT_SPRING_WATER): filled at MM's
  springs (En_Test5 in the grottos and elsewhere), poured from the bottle as MM's Obj_Aqua. That waters
  MM's soft soil (Obj_Bean, ported: the field's sprouts can't grow until then) and the hot water melts
  ice (Obj_Ice_Poly, ported); hot water cools off after a while, as in MM.
- **MM's other bottle contents:** the Deku Princess, Zora eggs, the magic mushroom, Chateau Romani,
  milk and half milk, gold dust, the seahorse, the Hylian loach, and MM's big poe. The ones OoT also
  has (the potions, fairies, bugs, fish, poes) stay OoT's where they match. Each does what it does in MM.
- **On OoT's soft soil too** (the user's idea): pouring spring water on OoT's planted beans (OoT's
  Obj_Bean) waters them as well, a bean plant growing without waiting for the next age. Decide how
  that sits with OoT's seven-years wait (it would let young Link ride the leaf).
