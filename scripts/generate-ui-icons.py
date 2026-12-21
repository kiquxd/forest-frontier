#!/usr/bin/env python3
"""Generate native pixel-art PNG icons and a batched atlas; no dependencies."""
from pathlib import Path
import json, math, struct, zlib
ROOT=Path(__file__).resolve().parents[1]
DEST=ROOT/'assets/ui'
DEST.mkdir(parents=True,exist_ok=True)
INK=(37,49,43,255); GOLD=(234,191,100,255); GREEN=(108,169,107,255); BLUE=(103,181,202,255); WHITE=(225,228,207,255)

def png(path,w,h,pixels):
    def chunk(kind,data): return struct.pack('!I',len(data))+kind+data+struct.pack('!I',zlib.crc32(kind+data)&0xffffffff)
    raw=b''.join(b'\0'+bytes(sum(pixels[y*w:(y+1)*w],())) for y in range(h))
    path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('!IIBBBBB',w,h,8,6,0,0,0))+chunk(b'IDAT',zlib.compress(raw,9))+chunk(b'IEND',b''))

def artwork(kind,color=GOLD,key=''):
    p=[(0,0,0,0)]*1024
    def pixel(x,y,c):
        if 0<=x<32 and 0<=y<32:p[y*32+x]=c
    def rect(x,y,w,h,c):
        for yy in range(y,y+h):
            for xx in range(x,x+w):pixel(xx,yy,c)
    def line(x,y,xx,yy,c,width=1):
        n=max(abs(xx-x),abs(yy-y),1)
        for i in range(n+1):rect(round(x+(xx-x)*i/n),round(y+(yy-y)*i/n),width,width,c)
    def circle(x,y,r,c):
        for yy in range(y-r,y+r+1):
            for xx in range(x-r,x+r+1):
                if (xx-x)**2+(yy-y)**2<=r*r:pixel(xx,yy,c)
    def poly(points,c):
        for yy in range(32):
            for xx in range(32):
                inside=False
                for i,a in enumerate(points):
                    b=points[(i+1)%len(points)]
                    if (a[1]>yy)!=(b[1]>yy) and xx<(b[0]-a[0])*(yy-a[1])/(b[1]-a[1])+a[0]:inside=not inside
                if inside:pixel(xx,yy,c)
    # A consistent shadow keeps all icons legible on both tree-cell colors.
    rect(7,26,19,2,(19,30,26,150))
    bronze=(188,112,58,255); red=(211,78,65,255); cyan=(94,221,209,255)
    lilac=(180,141,245,255); brass=(255,220,127,255); ice=(182,215,228,255)
    def star(x,y,c=WHITE):
        rect(x-2,y,5,1,c)
        rect(x,y-2,1,5,c)
    if kind=='specialty_village':
        # Hinged lid, comb and winding handle.
        rect(5,9,20,17,bronze)
        rect(7,11,16,6,INK)
        for x in range(8,23,3):rect(x,12,2,4,brass)
        rect(5,18,20,2,GOLD)
        rect(13,19,4,4,brass)
        line(25,21,28,21,GOLD,2)
        rect(28,16,2,6,GOLD)
        circle(12,6,2,cyan)
        rect(13,2,2,5,cyan)
        rect(14,2,6,2,cyan)
        circle(19,5,2,cyan)
    elif kind=='specialty_forge':
        circle(15,22,8,red)
        circle(15,22,5,bronze)
        circle(15,7,5,ice)
        rect(12,9,7,8,ice)
        rect(8,15,15,5,GOLD)
        rect(6,18,19,3,WHITE)
        star(15,24,brass)
        rect(13,5,3,3,WHITE)
    elif kind=='specialty_port':
        circle(16,16,13,bronze)
        circle(16,16,11,brass)
        circle(16,16,9,INK)
        for x,y in [(15,7),(23,15),(7,15),(15,23)]:rect(x,y,2,2,WHITE)
        line(15,15,19,10,WHITE,2)
        line(15,15,11,14,WHITE,2)
        for x in range(10,22):pixel(x,20+round(math.sin(x)),cyan)
        circle(16,16,2,GOLD)
    elif kind=='specialty_raiders':
        rect(5,4,3,25,GOLD)
        poly([(6,2),(10,7),(3,7)],WHITE)
        poly([(8,6),(17,5),(26,8),(30,6),(26,14),(29,23),(17,20),(8,22)],red)
        poly([(19,7),(12,15),(17,15),(15,20),(24,12),(19,12)],brass)
        for y in (8,17):rect(5,y,5,2,ice)
    elif kind=='specialty_academy':
        poly([(3,8),(13,5),(17,8),(27,5),(29,25),(18,28),(13,25),(3,27)],lilac)
        rect(5,9,21,14,WHITE)
        line(15,9,15,25,bronze,2)
        line(6,20,23,11,BLUE,2)
        poly([(18,3),(12,12),(18,19),(24,11)],cyan)
        poly([(18,3),(18,17),(23,11)],lilac)
        star(19,8)
    elif kind=='specialty_divers':
        poly([(16,28),(3,15),(5,8),(12,5),(18,4),(27,9),(30,16)],BLUE)
        for x in (5,11,18,25):line(15,25,x,9,cyan,2)
        circle(16,19,8,lilac)
        circle(15,18,6,WHITE)
        circle(13,16,2,(255,255,255,255))
        star(24,7,brass)
    elif kind=='specialty_engineers':
        for x in (12,18):line(x,20,x-2,28,GOLD,2)
        poly([(3,10),(15,16),(22,12),(22,20),(13,24),(7,20)],bronze)
        line(20,18,17,7,brass,3)
        circle(19,7,4,GOLD)
        line(22,7,29,9,WHITE,2)
        rect(19,5,2,2,INK)
        circle(12,18,5,brass)
        circle(12,18,3,INK)
        circle(12,18,1,cyan)
    elif kind=='specialty_ancients':
        rect(14,5,4,22,bronze)
        rect(8,26,16,3,GOLD)
        for tilt,c in [(-1,cyan),(1,brass)]:
            for step in range(110):
                a=step*math.pi/55
                x,y=12*math.cos(a),5*math.sin(a)
                rect(round(15+x),round(14+y+tilt*x*.55),2,2,c)
        circle(16,15,5,GOLD)
        star(15,14)
        circle(25,8,3,lilac)
        circle(6,21,3,cyan)
    elif kind=='wood':
        for x,y in [(3,20),(13,22),(8,13)]:
            line(x,y,x+10,y-8,bronze,8)
            line(x+1,y+1,x+11,y-7,GOLD,2)
            circle(x+3,y+4,4,brass)
            circle(x+3,y+4,2,bronze)
    elif kind=='steel':
        for x,y in [(3,19),(13,21),(8,12)]:
            poly([(x,y),(x+9,y-6),(x+15,y-6),(x+16,y),(x+7,y+6),(x,y+6)],BLUE)
            poly([(x,y),(x+9,y-6),(x+15,y-6),(x+7,y)],WHITE)
            rect(x,y,7,5,ice)
    elif kind=='crystal':
        for x,y,c in [(4,12,BLUE),(18,9,lilac),(10,3,cyan)]:
            poly([(x,y+6),(x+5,y),(x+10,y+6),(x+7,26),(x+2,27)],c)
            line(x+4,y+3,x+3,22,WHITE,2)
    elif kind=='core':
        for x in (6,13,20):
            rect(x,4,4,24,bronze)
            rect(4,x,24,4,bronze)
        rect(7,7,18,18,GOLD)
        rect(9,9,14,14,INK)
        circle(16,16,6,cyan)
        star(15,15)
    elif kind=='relic':
        poly([(16,2),(28,10),(25,23),(16,30),(6,23),(4,10)],brass)
        poly([(16,5),(25,11),(22,21),(16,26),(9,21),(7,11)],lilac)
        poly([(16,8),(22,15),(16,23),(10,15)],INK)
        star(16,15,brass)
    elif kind=='armor':
        poly([(5,4),(12,4),(16,10),(20,4),(27,4),(24,13),(26,24),
              (16,29),(6,24),(8,13)],bronze)
        line(6,5,15,12,GOLD,2)
        line(16,12,24,5,GOLD,2)
        for y in (14,19,24):
            line(9,y-2,16,y,brass)
            line(16,y,22,y-2,brass)
        rect(7,19,18,3,INK)
        rect(13,18,6,5,GOLD)
    elif kind=='pickaxe':
        line(6,26,20,7,bronze,4)
        poly([(4,8),(10,4),(18,4),(25,9),(29,19),(20,12),(11,8)],ice)
        line(10,4,17,4,WHITE,2)
        rect(14,6,5,5,GOLD)
    elif kind=='sonar':
        circle(16,16,13,ice)
        circle(16,16,11,INK)
        circle(16,16,7,GREEN)
        circle(16,16,6,INK)
        poly([(16,16),(18,6),(26,11)],cyan)
        for x,y in [(11,11),(9,20),(20,21)]:circle(x,y,1,brass)
    elif kind=='oxygen':
        for x in (7,17):
            rect(x+3,3,3,5,GOLD)
            circle(x+4,11,4,ice)
            rect(x,11,9,16,BLUE)
            rect(x+2,11,2,14,WHITE)
        for y in (13,21):rect(6,y,21,3,bronze)
    elif kind=='field_brew':
        rect(9,11,14,16,GREEN)
        rect(11,7,10,5,WHITE)
        rect(12,4,8,4,bronze)
        rect(14,14,4,10,WHITE)
        rect(11,17,10,4,WHITE)
        poly([(19,11),(24,4),(29,5),(26,10)],cyan)
    elif key=='weapon_crossbow':
        line(14,26,14,5,bronze,4)
        line(3,19,14,8,GOLD,3)
        line(15,8,26,19,GOLD,3)
        rect(4,20,24,1,WHITE)
        line(15,19,15,5,ice,2)
        poly([(12,7),(16,1),(20,7)],WHITE)
    elif kind=='blade':
        metal={'wood_sword':bronze,'crystal_blade':cyan,'relic_sword':lilac}.get(key[7:],ice)
        width=1 if key=='weapon_rapier' else 5 if key=='weapon_greatsword' else 3
        end=9 if key=='weapon_dagger' else 3
        line(5,25,12,18,bronze,3)
        poly([(12-width,20-width),(30-end-width,end),(31-end,end-1),(31-end,end+width),(12+width,20+width)],metal)
        line(12,19,30-end,end,WHITE)
        line(7,15,16,24,GOLD,3)
        circle(6,26,2,GOLD)
        if key=='weapon_rapier':circle(11,21,4,brass);circle(11,21,2,INK)
        if key=='weapon_relic_sword':star(22,8,brass)
    elif kind=='heart':
        poly([(4,9),(8,4),(14,4),(16,8),(19,4),(25,4),(29,9),(27,18),(16,28),(5,18)],(208,104,112,255));rect(9,7,4,4,(242,168,159,255))
    elif kind=='person':
        circle(16,9,6,(222,179,137,255));poly([(10,17),(22,17),(26,29),(6,29)],GREEN);rect(15,18,3,10,GOLD)
    elif kind=='map':
        poly([(3,7),(11,4),(21,7),(29,4),(29,26),(21,29),(11,26),(3,29)],WHITE);line(11,5,11,25,GREEN);line(21,8,21,27,GREEN);line(5,23,25,13,BLUE,2);line(14,13,20,19,GOLD,2);line(14,19,20,13,GOLD,2)
    elif kind in ('repair','engineering','citizen_engineering','craft_items','crafting','apprenticeship'):
        line(8,27,24,8,GOLD,3);circle(22,8,7,WHITE);circle(23,7,3,INK);rect(25,2,7,5,(0,0,0,0));circle(8,26,3,WHITE)
    elif kind=='reeds':
        for xx in (8,16,23):
            line(xx,28,xx+2,5,GREEN,2);rect(xx,4,5,8,(178,144,79,255));line(xx,23,xx-4,16,GREEN,2)
    elif kind in ('gathering','gather_sites'):
        rect(14,15,5,11,(147,102,59,255));poly([(16,2),(4,20),(28,20)],GREEN);poly([(16,3),(9,14),(23,14)],(149,199,122,255))
    elif kind=='stone':poly([(5,23),(7,10),(17,5),(27,13),(26,25)],(156,173,166,255));poly([(7,10),(17,5),(18,16),(5,23)],WHITE)
    elif kind in ('berries','medicine','potion'):
        if kind=='potion':rect(13,4,7,4,GOLD);rect(12,8,9,6,WHITE);circle(16,20,9,BLUE);rect(11,16,3,7,WHITE)
        else:
            for x,y in [(10,18),(21,18),(16,24)]:circle(x,y,6,(193,93,116,255));circle(x-2,y-2,2,(238,160,155,255))
            poly([(14,13),(9,5),(21,8)],GREEN)
    elif kind in ('rod','fishing','catch_fish'):
        line(7,27,17,4,GOLD,2);line(17,4,25,15,WHITE);line(25,15,25,23,WHITE);circle(24,24,2,BLUE)
    elif kind=='fish':
        poly([(4,16),(14,7),(25,11),(29,6),(29,26),(24,22),(14,25)],BLUE);circle(12,14,2,INK);line(17,11,21,20,WHITE)
    elif kind=='leather':poly([(8,5),(15,9),(24,4),(28,12),(24,18),(26,27),(16,24),(6,28),(9,19),(4,11)],(168,118,70,255));line(11,13,19,23,GOLD,2)
    elif kind=='pearl':
        circle(16,16,11,lilac)
        circle(15,15,9,WHITE)
        circle(12,12,3,(255,255,255,255))
        star(23,7,cyan)
    elif kind=='copper':
        for x,y in [(4,14),(14,16),(10,6)]:
            poly([(x,y+4),(x+6,y),(x+13,y+4),(x+9,y+11),(x+2,y+9)],color)
            poly([(x,y+4),(x+6,y),(x+11,y+3),(x+5,y+5)],brass)
            line(x+6,y+6,x+8,y+9,bronze,2)
    elif kind=='iron':
        poly([(6,22),(10,8),(21,5),(27,20),(18,27)],color)
        poly([(10,8),(16,11),(18,27),(6,22)],WHITE)
        line(20,10,19,19,INK,2)
        rect(13,16,3,4,BLUE)
    elif kind in ('sword','spear','axe','club','hammer','combat','tools','arrows'):
        if kind=='spear':line(8,27,22,6,(159,114,67,255),2);poly([(19,8),(25,2),(24,12)],WHITE)
        elif kind in ('axe','tools'):line(10,27,20,6,GOLD,3);poly([(9,7),(23,4),(27,13),(15,16)],color)
        elif kind in ('club','hammer'):line(10,27,20,9,GOLD,3);rect(11,5,16,8,color)
        elif kind=='arrows':
            for x in (9,15,21):line(x,26,x+2,5,GOLD);poly([(x-1,7),(x+2,2),(x+5,7)],WHITE)
        else:line(7,26,12,21,GOLD,3);poly([(11,19),(23,4),(28,3),(27,9),(15,23)],color);line(8,16,20,26,GOLD,3)
    elif kind=='bow':line(9,5,9,26,WHITE);line(9,5,21,12,GOLD,2);line(21,12,21,20,GOLD,2);line(21,20,9,26,GOLD,2);line(5,16,27,16,WHITE)
    elif kind in ('outfit','field_safety'):
        poly([(11,5),(16,9),(21,5),(28,12),(24,17),(21,14),(22,27),(9,27),(10,14),(7,17),(3,12)],color);rect(14,12,3,12,WHITE)
    elif kind=='raft':
        for x in (7,13,19,25):line(x,7,x,26,GOLD,4)
        line(4,12,28,12,GREEN,2);line(4,22,28,22,GREEN,2)
    elif kind=='canoe':
        poly([(2,19),(9,14),(24,14),(30,19),(24,24),(9,24)],GOLD);line(8,19,25,19,INK,3);line(11,9,22,28,WHITE,2)
    elif kind in ('survey_cutter','caravel','research_brig','expedition_barque','polar_schooner','floating_laboratory'):
        hull = {'survey_cutter':cyan,'caravel':red,'research_brig':BLUE,
                'expedition_barque':GREEN,'polar_schooner':WHITE,
                'floating_laboratory':(175,106,181,255)}[kind]
        poly([(2,21),(29,21),(22,28),(8,28)],hull)
        line(3,22,27,22,GOLD,1)
        masts = 3 if kind=='expedition_barque' else 1 if kind in ('survey_cutter','floating_laboratory') else 2
        for i in range(masts):
            x = 14+(2*i-masts+1)*5
            line(x,4,x,21,GOLD,1)
            if kind in ('research_brig','expedition_barque'):
                rect(x-3,7,7,12,WHITE)
                rect(x-3,11,7,2,hull)
            else:
                poly([(x+1,5),(x+9,19),(x+1,19)],WHITE)
            rect(x,3,5,2,hull)
        if kind=='floating_laboratory':
            circle(8,17,5,BLUE)
            line(5,16,13,10,GOLD,2)
    elif kind in ('boat','skiff','ship','cutter','brigantine','flagship','sailing','navigation_school'):
        poly([(3,22),(29,22),(23,28),(9,28)],GOLD)
        if kind in ('boat','skiff'):
            line(9,17,23,27,WHITE,2);line(23,17,9,27,WHITE,2)
        else:
            masts=3 if kind=='flagship' else 2 if kind=='brigantine' else 1
            for mast in range(masts):
                x=8+mast*8 if masts>1 else 16
                line(x,5,x,23,WHITE,2);poly([(x+2,5),(x+10,20),(x+2,20)],WHITE)
    elif kind in ('submarine','diving'):
        circle(9,19,6,color);circle(23,19,6,color);rect(9,13,14,12,color);rect(14,7,8,6,color);line(19,7,19,3,GOLD,2)
        for x in (9,16,23):circle(x,18,2,BLUE)
    elif kind in ('town','construction','fortification','town_orders','diplomacy','diplomatic_corps','civic_charter'):
        rect(7,14,19,13,color);poly([(4,14),(16,3),(29,14)],GOLD);rect(13,19,6,8,INK);rect(9,17,3,4,BLUE);rect(22,17,3,4,BLUE)
    elif kind=='campfire':line(5,27,26,23,GOLD,3);line(5,23,26,27,GOLD,3);poly([(9,23),(12,9),(17,15),(21,5),(25,23)],(231,131,67,255));poly([(14,23),(18,14),(22,23)],GOLD)
    elif kind in ('coins','trading','commerce_school'):
        for x,y in [(12,21),(22,17),(14,9)]:circle(x,y,6,GOLD);circle(x,y,3,(191,140,66,255));line(x,y-2,x,y+2,WHITE)
    else:
        rect(5,6,23,21,color);rect(15,6,2,21,INK);line(9,11,12,11,WHITE);line(20,11,24,11,WHITE);line(9,17,12,17,WHITE);line(20,17,24,17,WHITE)
    if key=='weapon_halberd':
        poly([(12,4),(22,9),(28,19),(17,15),(11,10)],ice)
    if key=='weapon_tidal_spear':
        for delta in (-4,4):line(19,11,22+delta,3+delta,cyan,2)
        circle(19,11,3,cyan)
    if key=='weapon_iron_axe':line(11,11,14,15,WHITE,3)
    if kind=='outfit':
        rect(10,19,12,3,bronze)
        rect(14,19,4,3,brass)
        if key in ('outfit_diplomat','outfit_merchant','outfit_scholar'):
            line(10,8,19,23,brass,2)
            circle(19,14,3,cyan if key=='outfit_scholar' else red)
        elif key in ('outfit_guard','outfit_leather_armor'):
            for x in (6,20):rect(x,8,6,5,ice if key=='outfit_guard' else bronze)
            rect(12,11,8,7,GOLD)
        elif key=='outfit_diver':
            circle(16,9,7,GOLD)
            circle(16,9,5,BLUE)
            rect(13,6,4,2,WHITE)
        elif key=='outfit_sailor':
            for y in (11,15,23):rect(10,y,12,2,WHITE)
        elif key=='outfit_artisan':
            rect(11,11,10,15,bronze)
            rect(13,18,6,4,brass)
        elif key in ('outfit_hunter','outfit_forager'):
            poly([(8,12),(10,5),(16,2),(23,9),(21,15),(16,10)],color)
            line(8,9,21,21,bronze,3)
    if kind=='skiff':line(16,9,16,21,GOLD,2);poly([(17,9),(26,18),(17,18)],WHITE)
    if kind=='cutter':poly([(14,6),(5,20),(14,20)],cyan)
    if kind=='flagship':rect(8,3,17,3,red)
    # A one-pixel keyline, upper-left light and lower rim remain legible
    # after the 64 px atlas is scaled down to ledger badges.
    if key.startswith(('good_','specialty_','weapon_','vessel_','outfit_')) or kind in (
            'potion','field_brew','armor','repair','axe','pickaxe','campfire','arrows',
            'sonar','oxygen','rod','boat','ship','submarine'):
        source=p.copy()
        def solid(x,y):
            return 0<=x<32 and 0<=y<32 and source[y*32+x][3]==255
        for y in range(32):
            for x in range(32):
                if not solid(x,y):
                    if any(solid(x+dx,y+dy) for dx,dy in ((0,1),(0,-1),(1,0),(-1,0))):
                        pixel(x,y,(12,27,31,255))
                    continue
                light=35 if not solid(x-1,y-1) else -48 if not solid(x+1,y+1) else (14-y)
                rgb=source[y*32+x][:3]
                pixel(x,y,tuple(max(0,min(255,v+light)) for v in rgb)+(255,))
    return [p[(y//2)*32+x//2] for y in range(64) for x in range(64)]

icons={}
def add(key,kind,color=GOLD):icons[key]=artwork(kind,color,key)
for i,kind in enumerate(['wood','stone','berries','reeds','fish','leather','iron','copper','crystal','pearl','steel','core','relic']):
    add('good_'+str(i),kind,{'iron':(141,167,184,255),'copper':(224,126,69,255)}.get(kind,GOLD))
for kind in ['coins','potion','campfire','arrows','repair','axe','pickaxe','rod','boat','ship','submarine','sonar','oxygen','town','book','heart','person','map','gather_sites','craft_items','catch_fish','town_orders','civic_charter']:add(kind,kind)
for path in sorted((ROOT/'content/weapons').glob('*.json')):
    item=json.loads(path.read_text());add('weapon_'+item['id'],item['kind'],[(201,205,179,255),(146,198,195,255),(205,160,213,255)][item['rarity']%3])
for path in sorted((ROOT/'content/outfits').glob('*.json')):
    item=json.loads(path.read_text());add('outfit_'+item['id'],'outfit',tuple(item['color'])+(255,))
for key in ['gathering','trading','crafting','tools','combat','fishing','sailing','medicine','construction','diplomacy','engineering']:add('skill_'+key,key)
for path in sorted((ROOT/'content/settlements').glob('*.json')):
    item=json.loads(path.read_text());add('tech_'+item['technology'],item['technology'])
for key in ['apprenticeship','field_safety','commerce_school','navigation_school','citizen_engineering','diplomatic_corps','guild_charter']:add('tech_'+key,key)
add('tech_civic_charter','civic_charter')
for key,kind in [('cartography','map'),('astronomy','navigation_school'),
                 ('meteorology','sailing'),('preservation','good_4'),
                 ('marine_medicine','potion'),('oceanography','sonar')]:
    add('tech_'+key,kind)
for path in sorted((ROOT/'content/vessels').glob('*.json')):
    vessel=json.loads(path.read_text())
    kind=vessel['id']
    add('vessel_'+vessel['id'],kind,tuple(vessel.get('color',GOLD)))
add('field_brew','field_brew')
add('armor','armor')
for path in sorted((ROOT/'content/settlements').glob('*.json')):
    key='specialty_'+json.loads(path.read_text())['id']
    add(key,key)
keys=list(icons);width=16*64;height=math.ceil(len(keys)/16)*64;atlas=[(0,0,0,0)]*(width*height)
for i,key in enumerate(keys):
    pixels=icons[key];png(DEST/(key+'.png'),64,64,pixels)
    for y in range(64):
        start=(i//16*64+y)*width+i%16*64;atlas[start:start+64]=pixels[y*64:(y+1)*64]
png(DEST/'icons.png',width,height,atlas)
(DEST/'icons.json').write_text(json.dumps(keys,indent=2)+'\n')
print(f'Generated {len(keys)} icons and {width}x{height} PNG atlas')
