"""Builds the stream avatar manifest from the LPC generator's definitions (data only).

Output (avatars/manifest.txt):
  PAL  <material> <palette> #rrggbb...           recolor palettes (first = the sheets' base colors)
  ITEM <name> <sex> <z> <material> <dir> <anims> <variants>
       one line per layer; files are <dir><anim>.png, or <dir><anim>/<variant>.png for
       pre-colored items (material "variant"). <anims> lists the animations the layer has.
  LOOK <name> <weight> <sexes> <skins> <slot>=<item|item|->...
       an archetype: a username hashes to a look, then to one option per slot.
       "slot:male=" applies only to that body.
Also writes lpc-needed2.txt (sheet files to check out) and avatars/CREDITS.txt.
"""
import json, glob, sys, collections
root = 'lpc/sheet_definitions'
files = set(l.strip() for l in open('lpc-all.txt', encoding='utf-8'))
ANIMS = ['walk', 'idle', 'sit', 'emote', 'spellcast', 'slash', 'hurt']
# Layers worn on the body need every animation; held things may miss some
# (the viewer reuses their walk frame for idle and emote, and hides them otherwise).
PARTIAL_OK = ('weapon', 'shield', 'cape', 'quiver')
CORE = ['walk', 'spellcast', 'slash', 'hurt']   # wearables need at least these

defs = {}
for f in glob.glob(f'{root}/**/*.json', recursive=True):
    name = f.replace('\\', '/').rsplit('/', 1)[1][:-5]
    if not name.startswith('meta_'): defs[name] = (f, json.load(open(f, encoding='utf-8')))

PREFERRED_VARIANTS = {
    'hat_formal_crown': ['crown_gold'], 'hat_formal_tiara': ['gold', 'silver'],
    'shield_round': ['brown', 'gold', 'silver'], 'shield_spartan': None, 'shield_crusader': None,
}
DEFAULT_HAT = ['black', 'brown', 'maroon', 'navy', 'forest', 'leather', 'purple', 'red', 'charcoal', 'blue']
DEFAULT_METAL = ['steel', 'iron', 'gold', 'bronze']
DEFAULT_WOOD = ['medium', 'dark', 'light']

def material(d):
    rec = d.get('recolors', {})
    m = rec.get('material') or (rec.get('color_1') or {}).get('material') or ('body' if d.get('match_body_color') else '')
    if not m and d.get('variants'): return 'variant'
    return m if m in ('body', 'hair', 'cloth', 'metal', 'wood') else ('variant' if d.get('variants') else 'none')

items, needed, credits_for, report = {}, set(), [], []
def load_item(name):
    if name in items: return items[name]
    if name not in defs: report.append(f'missing definition {name}'); items[name] = None; return None
    f, d = defs[name]
    mat = material(d)
    layers = [d[k] for k in sorted(d, key=lambda k: int(k.split('_')[1]) if k.startswith('layer_') else 0)
              if k.startswith('layer_') and 'custom_animation' not in d[k]]
    variants = None
    if mat == 'variant':
        allv = d.get('variants') or []
        want = PREFERRED_VARIANTS.get(name, 'auto')
        if want == 'auto':
            pool = DEFAULT_METAL if name.startswith('weapon_sword') or name.startswith('weapon_blunt') else \
                   DEFAULT_WOOD + DEFAULT_METAL if name.startswith('weapon_') else DEFAULT_HAT
            want = [v for v in pool if v in allv][:5] or allv[:3]
        elif want is None: want = allv[:3]
        variants = [v for v in want if v in allv and ' ' not in v] or [v for v in allv if ' ' not in v][:3]
    out = []
    for sex in ('male', 'female'):
        for L in layers:
            p = L.get(sex)
            if not p: continue
            def has(a):
                if variants: return all(f'spritesheets/{p}{a}/{v}.png' in files for v in variants)
                return f'spritesheets/{p}{a}.png' in files
            anims = [a for a in ANIMS if has(a)]
            if 'walk' not in anims: continue
            out.append((sex, L.get('zPos', 0), mat, f'spritesheets/{p}', anims, variants))
    items[name] = out or None
    if not out: report.append(f'no usable layers {name}')
    else:
        for c in d.get('credits', []):
            credits_for.append(f"{name}: {c.get('file','')} — by {', '.join(c.get('authors', []))} — {' / '.join(c.get('licenses', []))}\n    {' '.join(c.get('urls', []))}")
    return items[name]

HUMAN = 'light,amber,olive,taupe,bronze,brown,black'
GREEN = 'green,dark_green,bright_green,pale_green'
FUR = 'fur_black,fur_brown,fur_copper,fur_gold,fur_grey,fur_tan,fur_white'
UNDEAD = 'zombie,zombie_green'
HAIR = ('hair_bob|hair_afro|hair_bangs|hair_bedhead|hair_buzzcut|hair_cornrows|hair_cowlick|hair_curly_short|hair_curly_long|'
        'hair_curtains|hair_bangsshort|hair_messy1|hair_pixie|hair_spiked|hair_long|hair_parted|hair_mop|hair_natural|hair_dreadlocks_short')
SHORT_HAIR = 'hair_buzzcut|hair_bob|hair_messy1|hair_parted|hair_spiked|hair_cowlick|hair_bedhead'
SHIRTS = ('torso_clothes_shortsleeve|torso_clothes_shortsleeve_polo|torso_clothes_longsleeve|torso_clothes_longsleeve2|'
          'torso_clothes_longsleeve2_vneck|torso_clothes_sleeveless_tanktop|torso_clothes_sleeveless|torso_clothes_tshirt|torso_clothes_longsleeve2_cardigan')
PANTS = 'legs_pants|legs_pants2|legs_shorts|legs_cuffed'
FEET = 'feet_shoes_basic|feet_boots_basic|feet_shoes_sara|feet_boots_fold|feet_shoes_revised'
HEAD_M = 'head:male=heads_human_male|heads_human_male|heads_human_male|heads_human_male|heads_human_male_plump|heads_human_male_gaunt'
HEAD_F = 'head:female=heads_human_female|heads_human_female|heads_human_female|heads_human_female|heads_human_female_small'
BEARDS = 'beard:male=-|-|-|-|beards_5oclock_shadow|beards_trimmed|beards_beard|beards_mustache|beards_medium|beards_bigstache'

LOOKS = [
  ('casual', 30, 'male,female', HUMAN, [HEAD_M, HEAD_F, 'hair=' + HAIR, BEARDS,
      'hat=-|-|-|-|-|-|-|hat_cap_leather|hat_formal_bowler|hat_formal_tophat|hat_holiday_santa',
      'shirt=' + SHIRTS, 'legs=' + PANTS + '|legs:female=legs_skirts_plain|' + PANTS, 'feet=' + FEET]),
  ('knight', 9, 'male,female', HUMAN, [HEAD_M, HEAD_F, 'hair=' + SHORT_HAIR,
      'hat=hat_helmet_armet|hat_helmet_barbuta|hat_helmet_bascinet|hat_helmet_close|hat_helmet_greathelm|hat_helmet_flattop|hat_helmet_sugarloaf|hat_helmet_norman|hat_helmet_nasal|hat_helmet_kettle|hat_helmet_bascinet_round',
      'shirt=torso_clothes_longsleeve', 'armor=torso_armour_plate|torso_armour_plate|torso_chainmail', 'arms=arms_armour',
      'legs=legs_armour|legs_pants', 'feet=feet_armour', 'cape=-|-|cape_solid',
      'weapon=weapon_sword_arming|weapon_sword_arming|weapon_sword_longsword',
      'shield=shield_heater_revised_paint|shield_heater_revised_trim|shield_crusader|shield_spartan|shield_round|-']),
  ('barbarian', 7, 'male,male,female', HUMAN, [HEAD_M, HEAD_F, 'hair=hair_long|hair_dreadlocks_short|hair_messy1|hair_curly_long|hair_buzzcut',
      'beard:male=beards_beard|beards_winter|beards_medium|beards_trimmed',
      'hat=hat_helmet_barbarian|hat_helmet_barbarian_viking|hat_helmet_horned|hat_helmet_spangenhelm_viking|hat_helmet_barbarian_nasal|-',
      'shirt=-|torso_clothes_sleeveless_tanktop|torso_clothes_sleeveless', 'armor=torso_armour_leather|-',
      'legs=legs_pants|legs_shorts|legs_pants2', 'feet=feet_boots_basic|feet_boots_fold',
      'weapon=weapon_blunt_waraxe|weapon_blunt_mace|weapon_blunt_flail|weapon_blunt_waraxe', 'shield=-|-|shield_round']),
  ('ranger', 7, 'male,female', HUMAN, [HEAD_M, HEAD_F, 'hair=' + HAIR, 'hat=hat_hood_cloth|hat_hood_cloth|-|hat_cap_leather_feather',
      'shirt=torso_clothes_longsleeve|torso_clothes_longsleeve2', 'armor=torso_armour_leather', 'cape=cape_solid|cape_tattered|-',
      'legs=legs_pants|legs_pants2|legs_leggings', 'feet=feet_boots_basic|feet_boots_fold|feet_boots_rim',
      'weapon=weapon_polearm_spear|weapon_sword_dagger|weapon_polearm_spear', 'back=quiver']),
  ('wizard', 6, 'male,female', HUMAN, ['head:male=heads_human_male_elderly|heads_human_male|heads_human_male_gaunt',
      'head:female=heads_human_female_elderly|heads_human_female', 'hair=hair_long|hair_bob|hair_curly_long|hair_parted',
      'beard:male=beards_winter|beards_beard|beards_medium|-',
      'hat=hat_magic_wizard|hat_magic_wizard_belt|hat_magic_celestial|hat_magic_celestial_moon|-',
      'shirt=torso_clothes_robe', 'belt=belt_robe|belt_mage|-', 'feet=feet_slippers|feet_shoes_basic',
      'weapon=weapon_magic_gnarled|weapon_magic_simple|weapon_magic_crystal|weapon_magic_s|weapon_magic_loop']),
  ('pirate', 5, 'male,female', HUMAN, [HEAD_M, HEAD_F, 'hair=' + HAIR,
      'beard:male=beards_mustache|beards_handlebar|beards_beard|beards_chevron|-',
      'hat=hat_tricorne|hat_tricorne_captain|hat_bicorne_athwart_captain|hat_bicorne_athwart_basic_skull|hat_tricorne_captain_skull|hat_bandana',
      'shirt=torso_clothes_longsleeve_laced|torso_clothes_sleeveless_striped|torso_clothes_longsleeve2_scoop', 'vest=torso_clothes_vest_open|torso_clothes_vest|-',
      'legs=legs_pantaloons|legs_pants', 'feet=feet_boots_basic|feet_boots_fold',
      'weapon=weapon_sword_saber|weapon_sword_rapier|weapon_sword_saber']),
  ('royal', 4, 'male,female', HUMAN, [HEAD_M, HEAD_F, 'hair=' + HAIR, 'hat:male=hat_formal_crown', 'hat:female=hat_formal_tiara|hat_formal_crown',
      'shirt:male=torso_clothes_longsleeve_formal|torso_clothes_longsleeve_laced', 'shirt:female=torso_clothes_blouse_longsleeve|torso_clothes_longsleeve_formal',
      'cape=cape_trim|cape_solid', 'legs:male=legs_formal|legs_pants', 'legs:female=legs_skirt_belle|legs_skirts_slit|legs_formal',
      'feet=feet_shoes_revised|feet_boots_rim', 'weapon=-|-|weapon_sword_rapier']),
  ('orc', 7, 'male,female', GREEN, ['head:male=heads_orc_male|heads_orc_male|heads_goblin|heads_troll',
      'head:female=heads_orc_female|heads_orc_female|heads_goblin', 'hair=-|-|hair_long|hair_buzzcut|hair_dreadlocks_short',
      'hat=-|-|hat_helmet_barbarian|hat_helmet_horned|hat_helmet_spangenhelm',
      'shirt=-|torso_clothes_sleeveless|torso_clothes_sleeveless_tanktop', 'armor=torso_armour_leather|-|torso_armour_leather',
      'legs=legs_pants|legs_shorts|legs_pants2', 'feet=-|feet_boots_basic|feet_boots_fold',
      'weapon=weapon_blunt_waraxe|weapon_blunt_mace|weapon_blunt_flail', 'shield=-|-|shield_round']),
  ('beast', 9, 'male,female', FUR, ['head:male=heads_wolf_male|heads_wolf_male|heads_minotaur|heads_boarman|heads_rabbit|heads_mouse|heads_rat|heads_sheep|heads_pig',
      'head:female=heads_wolf_female|heads_wolf_female|heads_minotaur_female|heads_rabbit|heads_mouse|heads_sheep',
      'shirt=' + SHIRTS, 'armor=-|-|-|torso_armour_leather', 'legs=' + PANTS, 'feet=-|' + FEET, 'tail=-|tail_wolf_fluffy',
      'weapon=-|-|-|weapon_sword_arming|weapon_polearm_spear']),
  ('lizard', 4, 'male,female', GREEN + ',blue', ['head:male=heads_lizard_male|heads_alien', 'head:female=heads_lizard_female',
      'tail=tail_lizard', 'shirt=-|torso_clothes_sleeveless|torso_clothes_tunic', 'armor=-|torso_armour_leather',
      'legs=legs_pants|legs_shorts', 'weapon=-|weapon_polearm_spear|weapon_sword_dagger']),
  ('undead', 6, 'male,female', UNDEAD, ['head=heads_zombie|heads_zombie|heads_skeleton|heads_frankenstein|heads_vampire',
      'hair=-|-|hair_messy1|hair_long|hair_bedhead', 'shirt=torso_clothes_longsleeve|torso_clothes_tunic|torso_clothes_sleeveless|torso_clothes_longsleeve_formal',
      'extra=-|-|torso_bandages', 'cape=-|-|cape_tattered', 'legs=legs_pants|legs_pants2|legs_pantaloons', 'feet=-|feet_boots_basic|feet_shoes_basic',
      'weapon=-|-|weapon_sword_arming|weapon_polearm_scythe']),
]

lines = []
mats = {'body': ('body/body_ulpc.json', 'light'), 'hair': ('hair/hair_ulpc.json', 'orange'),
        'cloth': ('cloth/cloth_ulpc.json', 'white'), 'metal': ('metal/metal_ulpc.json', 'steel'), 'wood': ('wood/wood_ulpc.json', None)}
for mat, (f, base) in mats.items():
    pal = json.load(open('lpc/palette_definitions/' + f, encoding='utf-8'))
    base = base or next(iter(pal))
    for k in [base] + [k for k in pal if k != base]:
        lines.append(f'PAL {mat} {k} ' + ' '.join(c.lower() for c in pal[k]))

def expand(opt_text):
    return [o for o in opt_text.split('|')]

look_lines = []
for name, weight, sexes, skins, slots in LOOKS:
    parts = []
    for slot in slots:
        key, opts = slot.split('=', 1)
        # Allow "legs=...|legs:female=..." shorthand inside one entry.
        if '|legs:female=' in opts:
            a, b = opts.split('|legs:female=')
            slots_extra = [('legs:male', a), ('legs:female', b)]
        else:
            slots_extra = [(key, opts)]
        for k, o in slots_extra:
            kept = []
            for item in expand(o):
                if item == '-': kept.append('-'); continue
                layers = load_item(item)
                if not layers: continue
                sex_need = k.split(':')[1] if ':' in k else None
                if sex_need and not any(L[0] == sex_need for L in layers): report.append(f'{item}: no {sex_need} layer'); continue
                full = all(all(a in L[4] for a in CORE) for L in layers)
                if not full and not any(w in item for w in PARTIAL_OK):
                    report.append(f'{item}: partial {[L[4] for L in layers][:2]} (dropped)'); continue
                kept.append(item)
            if kept and any(x != '-' for x in kept): parts.append(f'{k}=' + '|'.join(kept))
    look_lines.append(f'LOOK {name} {weight} {sexes} {skins} ' + ' '.join(parts))

body = load_item('body')
for name, layers in sorted(items.items()):
    if not layers: continue
    for sex, z, mat, d, anims, variants in layers:
        lines.append(f'ITEM {name} {sex} {z} {mat} {d} {",".join(anims)} {",".join(variants) if variants else "-"}')
        for a in anims:
            if variants: needed.update(f'{d}{a}/{v}.png' for v in variants)
            else: needed.add(f'{d}{a}.png')
lines += look_lines
# Words in chat that pick a look, or a look with one head (see picks.h).
lines += ['WORDS ' + w for w in '''\
casual casual human villager peasant
knight knight paladin crusader
barbarian barbarian viking berserker
ranger ranger archer hunter
wizard wizard mage witch sorcerer sorceress warlock
pirate pirate buccaneer captain
royal royal king queen prince princess
orc orc ogre
orc:heads_goblin goblin
orc:heads_troll troll
beast beast furry
beast:heads_wolf wolf wolves werewolf
beast:heads_minotaur minotaur
beast:heads_boarman boar
beast:heads_rabbit rabbit bunny
beast:heads_mouse mouse
beast:heads_rat rat
beast:heads_sheep sheep
beast:heads_pig pig
lizard lizard reptile dragonborn
lizard:heads_alien alien
undead undead
undead:heads_zombie zombie
undead:heads_skeleton skeleton
undead:heads_vampire vampire
undead:heads_frankenstein frankenstein'''.splitlines()]
open('avatars/manifest.txt', 'w', encoding='utf-8').write('\n'.join(lines) + '\n')
open('lpc-needed2.txt', 'w', encoding='utf-8').write('\n'.join(sorted(needed)) + '\n')
open('avatars/CREDITS.txt', 'w', encoding='utf-8').write(
    'Stream avatars use art from the Liberated Pixel Cup (LPC) Universal Spritesheet Character Generator\n'
    'https://github.com/LiberatedPixelCup/Universal-LPC-Spritesheet-Character-Generator\n'
    'Licensed under CC-BY-SA 3.0 / GPL 3.0 / OGA-BY 3.0 (per layer). Artists:\n\n' + '\n'.join(credits_for) + '\n')
print('\n'.join(report))
print(len([n for n in items if items[n]]), 'items;', len(needed), 'files;', len(look_lines), 'looks')
for l in look_lines: print(l[:160])
