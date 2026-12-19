"""Repaint the Knowledge parchment and enamel roundels (offline, Pillow 13)."""

import json
import math
import random
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw


DEST = Path(__file__).resolve().parents[1] / "assets" / "ui"
INK, LIGHT, GOLD, OCHRE = "#14282e", "#fff1bd", "#f7bd55", "#ab5928"
WOOD, RUST, RED = "#87502c", "#b63f32", "#ee7146"
MINT, GREEN, TEAL = "#c5e890", "#55af70", "#176351"
ICE, SILVER, SLATE, SEA = "#e3fbf7", "#97bbc2", "#426778", "#38b4bb"
SIZE = 160
GROUPS = [
    ("#41765d", "gathering gather_sites fishing catch_fish medicine medical_care hospitals"),
    ("#a65630", "craft_items crafting tools combat construction engineering mining ironworking steelworking"),
    ("#28648f", "sailing navigation_school shipbuilding submarine diving geology crystallurgy ancient"),
    ("#78516a", "trading town_orders diplomacy commerce_school civic_charter guild_charter diplomatic_corps"),
    ("#427577", "apprenticeship militia citizen_engineering fortification"),
    ("#21567b", "cartography astronomy meteorology preservation marine_medicine oceanography"),
]


def roundel(key, backdrop):
    tile = Image.new("RGBA", (SIZE, SIZE))
    d = ImageDraw.Draw(tile)

    def poly(points, color, edge=INK, width=4):
        d.polygon(points, fill=color, outline=edge, width=width)

    def line(points, color, width=4):
        d.line(points, fill=color, width=width, joint="curve")

    def disk(x, y, radius, color, edge=INK, width=4):
        d.ellipse((x-radius, y-radius, x+radius, y+radius), color, edge, width)

    def bar(x, y, w, h, color, edge=INK, width=4):
        d.rectangle((x, y, x+w, y+h), color, edge, width)

    def star(x, y, r, color=LIGHT):
        poly([(x,y-r), (x+3,y-3), (x+r,y), (x+3,y+3),
              (x,y+r), (x-3,y+3), (x-r,y), (x-3,y-3)], color, None)

    def spoke(x, y, r, angle):
        return (round(x+r*math.cos(angle)), round(y+r*math.sin(angle)))

    disk(80, 80, 79, OCHRE, INK, 3)
    disk(80, 78, 75, GOLD, LIGHT, 2)
    disk(80, 80, 70, backdrop, INK, 5)
    for i in range(24):
        angle = i*math.pi/12
        poly([(80,80), spoke(80,80,65,angle), spoke(80,80,65,angle+.085)], "#ffffff12", None)
        disk(*spoke(80,80,72,angle), 2, INK if i%3 else LIGHT, None)
    # Keep enamel opaque under the translucent sunbeams.
    base = Image.new("RGBA", tile.size, backdrop)
    base.alpha_composite(tile)
    mask = Image.new("L", tile.size)
    ImageDraw.Draw(mask).ellipse((1,1,159,159),255)
    base.putalpha(mask)
    tile = base
    d = ImageDraw.Draw(tile)
    star(43, 48, 7)
    star(113, 38, 6)

    def pine(x, y, h):
        bar(x-4,y-h//2,8,h//2,WOOD,INK,2)
        for i in range(3):
            top = y-h+i*h//5
            w = h*(i+3)//17
            poly([(x,top),(x-w,top+h*2//5),(x+w,top+h*2//5)], GREEN)
            poly([(x,top+7),(x,top+h*2//5-3),(x+w-5,top+h*2//5-3)], TEAL, None)
            line([(x-2,top+8),(x-w+5,top+h*2//5-5)], MINT, 3)

    def leaf(x, y, sign):
        poly([(x,y),(x+sign*5,y-23),(x+sign*32,y-34),(x+sign*26,y-10)], GREEN, INK, 3)
        line([(x,y),(x+sign*23,y-25)], MINT, 3)

    def cross(x, y):
        line([(x-16,y),(x+16,y)], RUST, 12)
        line([(x,y-16),(x,y+16)], RUST, 12)

    def house(x, y, w, h, roof):
        bar(x-w,y-h,2*w,h,LIGHT)
        bar(x+w//3,y-h,w*2//3,h,GOLD,INK,3)
        poly([(x-w-9,y-h+5),(x,y-h-w),(x+w+9,y-h+5)], roof)
        line([(x-w,y-h),(x,y-h-w+6)], LIGHT, 3)
        bar(x-8,y-21,16,21,WOOD)

    def coin(x, y, r):
        disk(x,y,r,OCHRE)
        disk(x,y-3,r-4,GOLD,LIGHT,3)
        disk(x,y-3,r-10,None,OCHRE,3)
        poly([(x,y-r//2),(x+6,y-3),(x,y+r//2-5),(x-6,y-3)],LIGHT,OCHRE,2)

    def scroll(x, y):
        bar(x-29,y-37,58,74,LIGHT)
        for dy in (-41,30):
            d.rounded_rectangle((x-37,y+dy,x+36,y+dy+13),6,GOLD,INK,4)
        for i in range(4):
            line([(x-18,y-19+i*10),(x+15-i*2,y-19+i*10)],WOOD,3)
        disk(x+17,y+18,14,RUST)
        disk(x+17,y+18,6,GOLD,None)

    def hammer():
        line([(46,123),(100,43)],INK,21)
        line([(46,123),(100,43)],GOLD,12)
        line([(51,123),(103,46)],WOOD,5)
        poly([(51,48),(70,23),(129,65),(110,93)],SLATE)
        poly([(55,46),(71,27),(121,62),(102,71)],SILVER,None)
        line([(59,44),(72,31),(117,62)],ICE,5)
        line([(103,52),(89,73)],INK,4)

    def gear(x, y, r):
        teeth = [spoke(x,y,r if i%4 in (1,2) else .78*r,i*math.pi/20) for i in range(40)]
        poly(teeth,GOLD,INK,4)
        disk(x,y,r*.54,OCHRE,LIGHT,3)
        disk(x,y,r*.28,SLATE)

    if key == "gathering":
        pine(57,123,74)
        pine(103,120,67)
        pine(81,132,110)
        line([(46,122),(75,127),(106,123)],LIGHT,3)
    elif key == "gather_sites":
        d.arc((43,27,117,127),180,360,INK,13)
        d.arc((46,30,114,124),180,360,GOLD,6)
        leaf(69,83,-1)
        leaf(85,77,1)
        for x,y in [(60,74),(78,59),(97,71),(79,76)]:
            disk(x,y,13,RUST)
            disk(x-3,y-3,4,RED,None)
        poly([(30,77),(130,77),(110,124),(50,124)],OCHRE)
        for i in range(3):
            line([(40+i*5,85+i*12),(120-i*5,85+i*12)],GOLD,6)
        for x in range(56,112,16):
            line([(x,82),(x,119)],WOOD,3)
    elif key in ("medicine","medical_care"):
        if key == "medicine":
            line([(62,127),(89,49)],INK,8)
            for x,y in [(78,82),(69,108)]:
                leaf(x,y,1)
                leaf(x,y-14,-1)
            for x,y in [(80,43),(98,51),(95,34)]:
                disk(x,y,11,RED)
        else:
            bar(65,30,30,24,WOOD)
            bar(61,44,38,38,ICE)
            disk(80,93,39,ICE)
            disk(80,94,32,LIGHT,RUST,6)
            cross(80,94)
    elif key in ("hospitals","construction","citizen_engineering","fortification"):
        for x in (47,113):
            house(x,116,17,45,SLATE)
        house(80,124,29,60,RUST if key!="citizen_engineering" else SEA)
        if key == "hospitals":
            cross(80,83)
        elif key == "fortification":
            for x in (46,68,90,112):
                bar(x-8,70,17,27,SILVER)
            bar(36,88,88,30,SLATE)
            bar(68,95,24,24,WOOD)
        elif key == "citizen_engineering":
            gear(98,98,33)
        else:
            line([(42,112),(63,40)],WOOD,10)
            for y in range(64,112,12):
                line([(40,y),(62,y)],GOLD,4)
    elif key in ("trading","commerce_school"):
        if key=="trading":
            poly([(51,33),(106,33),(95,62),(124,96),(108,122),(52,123),(35,98),(65,60)],WOOD)
            line([(60,54),(99,54)],GOLD,9)
            line([(66,63),(48,94),(55,109)],OCHRE,8)
            coin(92,96,29)
        else:
            poly([(29,62),(42,39),(119,39),(131,62)],LIGHT)
            for x in (45,69,93,117):
                bar(x-8,45,16,20,RED,None)
                disk(x,65,9,RUST,None)
            bar(43,75,9,39,GOLD)
            bar(107,75,9,39,GOLD)
            bar(36,102,88,16,WOOD)
            coin(81,99,23)
    elif key in ("crafting","tools","craft_items","ironworking","steelworking"):
        if key=="tools":
            line([(47,43),(111,119)],INK,20)
            line([(47,43),(111,119)],ICE,11)
            disk(51,48,20,SILVER)
            disk(44,40,9,INK,None)
        if key in ("crafting","tools"):
            hammer()
        else:
            if key=="steelworking":
                poly([(69,92),(48,60),(76,68),(85,26),(110,69),(90,94)],RED)
                poly([(72,80),(83,58),(90,80)],GOLD,None)
            if key=="craft_items":
                bar(37,60,86,57,WOOD)
                bar(37,49,86,28,OCHRE)
                for x in (48,101):
                    bar(x,50,12,65,GOLD)
                bar(69,69,22,22,GOLD)
                disk(80,80,4,INK,None)
            else:
                poly([(23,66),(130,66),(119,87),(94,90),(95,103),(112,114),
                      (112,122),(51,122),(51,114),(69,101),(66,91),(37,83)],SLATE)
                line([(32,72),(123,72)],ICE,8)
                line([(75,92),(75,103),(60,115),(106,115)],SILVER,5)
                star(47,45,15)
    elif key in ("militia","combat"):
        for x in (0,160):
            def at(u,v):
                return (abs(x-u),v)
            line([at(47,117),at(104,56)],INK,19)
            line([at(47,117),at(104,56)],WOOD,11)
            poly([at(59,89),at(98,42),at(120,35),at(116,56),at(72,101)],ICE)
            line([at(71,95),at(111,47)],SILVER,5)
            line([at(49,81),at(81,111)],GOLD,9)
        if key=="militia":
            poly([(44,64),(80,51),(116,64),(109,104),(80,132),(51,104)],GOLD)
            poly([(53,69),(80,61),(107,69),(101,100),(80,121),(59,100)],RUST,None)
            star(80,88,18)
    elif key in ("geology","crystallurgy"):
        if key=="geology":
            poly([(20,107),(61,39),(83,75),(104,49),(137,108)],SLATE)
            poly([(44,74),(61,44),(77,75),(60,64)],ICE,None)
            line([(96,95),(116,119)],GOLD,13)
            disk(79,78,32,GOLD)
            disk(79,78,24,TEAL)
            star(78,73,15)
        else:
            for x,y in [(51,60),(108,52),(81,26)]:
                poly([(x-19,y+26),(x,y),(x+19,y+26),(x+12,115),(x,127),(x-12,112)],SEA)
                poly([(x-13,y+26),(x,y+8),(x,115)],ICE,None)
                poly([(x,y+30),(x+14,y+26),(x,114)],SLATE,None)
    elif key=="mining":
        line([(45,121),(104,51)],INK,21)
        line([(45,121),(104,51)],GOLD,12)
        line([(49,122),(107,52)],WOOD,5)
        poly([(34,34),(68,27),(99,40),(122,67),(129,111),(106,79),(78,55)],SILVER)
        line([(43,34),(68,32),(95,44),(115,65)],ICE,5)
        bar(80,39,20,21,WOOD)
        star(53,66,12)
    elif key in ("engineering","ancient"):
        gear(77,81,55)
        if key=="ancient":
            disk(77,81,31,TEAL)
            star(77,81,26)
        else:
            gear(111,106,26)
    elif key in ("fishing","catch_fish"):
        if key=="fishing":
            line([(38,112),(63,51),(111,32)],INK,12)
            line([(38,112),(63,51),(111,32)],GOLD,6)
            line([(111,32),(111,80)],ICE,3)
        y=95 if key=="fishing" else 77
        poly([(32,y),(56,y-21),(83,y-23),(105,y-6),(127,y-22),
              (124,y+22),(104,y+8),(71,y+23),(51,y+19)],SEA)
        line([(44,y+2),(69,y+14),(99,y+5)],ICE,6)
        disk(57,y-4,5,INK,None)
        line([(55,y+32),(103,y+29)],LIGHT,3)
    elif key in ("sailing","shipbuilding","submarine","diving"):
        for y in range(90,127,11):
            line([(37,y),(65,y-3),(96,y+2),(123,y-1)],SEA,5)
        if key=="diving":
            disk(80,76,45,GOLD)
            bar(63,24,34,14,WOOD)
            bar(49,111,62,12,OCHRE)
            disk(80,76,30,OCHRE)
            disk(80,76,23,SLATE)
            for x in (72,86):
                line([(x,58),(x,94)],GOLD,4)
            line([(60,76),(100,76)],GOLD,4)
        elif key=="submarine":
            line([(81,68),(81,43),(98,43)],GOLD,10)
            bar(64,54,32,28,OCHRE)
            d.rounded_rectangle((27,68,131,109),20,GOLD,INK,5)
            for x in (51,78,105):
                disk(x,86,10,SLATE)
        else:
            line([(79,31),(79,103)],WOOD,8)
            poly([(27,92),(132,89),(106,116),(48,114)],OCHRE)
            line([(33,95),(124,93)],GOLD,6)
            if key=="sailing":
                poly([(73,34),(73,85),(33,86)],LIGHT)
                poly([(84,44),(121,82),(84,82)],RED)
            else:
                for x in range(54,116,18):
                    line([(x,64),(x,106)],GOLD,6)
                line([(39,68),(116,68)],WOOD,9)
    elif key=="navigation_school":
        disk(80,80,50,GOLD)
        disk(80,80,42,TEAL)
        for i in range(8):
            a=i*math.pi/4
            poly([spoke(80,80,12,a-.4),spoke(80,80,39,a),spoke(80,80,12,a+.4)],LIGHT,None)
        poly([(51,111),(70,68),(111,49),(92,91)],RED)
        disk(80,80,10,GOLD)
    elif key in ("diplomacy","diplomatic_corps","guild_charter"):
        if key=="diplomatic_corps":
            for x,color in ((44,SEA),(84,RED)):
                line([(x,40),(x,117)],GOLD,5)
                poly([(x,42),(x+39,50),(x+39,85),(x,78)],color)
                disk(x,37,6,LIGHT)
        elif key=="guild_charter":
            scroll(73,77)
            gear(98,97,30)
        else:
            poly([(31,59),(50,75),(61,47),(80,72),(99,47),(111,70),
                  (128,59),(111,110),(49,110)],GOLD)
            line([(49,102),(111,102)],OCHRE,6)
            disk(80,87,9,RUST)
            star(80,39,15)
    elif key=="apprenticeship":
        for x in (0,160):
            poly([(80,62),(abs(x-64),48),(abs(x-30),44),
                  (abs(x-30),104),(abs(x-63),110),(80,121)],LIGHT)
            for y in (63,76,89):
                line([(abs(x-40),y),(abs(x-68),y+9)],WOOD,3)
    elif key in ("town_orders","civic_charter"):
        scroll(80,80)
        if key=="civic_charter":
            poly([(63,107),(101,41),(123,26),(119,59)],ICE)
            line([(66,110),(111,49)],SLATE,4)
    elif key == "cartography":
        poly([(32,48),(67,38),(91,48),(125,38),(125,110),(91,122),(67,111),(32,123)],LIGHT)
        line([(67,41),(67,110)],OCHRE)
        line([(91,50),(91,118)],OCHRE)
        poly([(38,56),(59,48),(73,78),(58,82),(47,107),(38,108)],GREEN)
        disk(101,83,27,SEA)
        star(101,83,23)
        poly([(89,98),(103,77),(114,68),(101,90)],RED,INK,2)
    elif key == "astronomy":
        disk(55,49,18,GOLD,None)
        disk(63,42,16,"#21567b",None)
        for x,y in [(86,35),(42,80),(120,97)]:
            star(x,y,10)
        line([(53,126),(82,84),(104,126)],INK,12)
        line([(53,126),(82,84),(104,126)],WOOD,6)
        poly([(37,94),(108,42),(124,70),(44,106)],GOLD)
        line([(103,45),(120,74)],ICE,7)
        disk(81,87,9,OCHRE)
    elif key == "meteorology":
        disk(99,57,25,GOLD)
        for x,y,r in [(48,77,18),(73,65,24),(101,77,20)]:
            disk(x,y,r,ICE)
        bar(48,70,53,21,ICE,None)
        poly([(79,83),(60,110),(76,110),(68,135),(106,96),(88,96),(96,83)],GOLD)
        for x in [46,117]:
            line([(x,103),(x-7,117)],SEA,6)
    elif key == "preservation":
        bar(49,44,62,81,WOOD)
        for x in [60,77,94]:
            line([(x,48),(x,121)],OCHRE,6)
        for y in [57,103]:
            bar(46,y,68,10,SILVER)
        d.ellipse((48,32,112,54),GOLD,INK,4)
        poly([(43,85),(65,70),(98,82),(116,69),(116,98),(98,87),(65,99)],ICE)
        disk(64,83,4,INK)
    elif key == "marine_medicine":
        disk(80,80,46,ICE)
        bar(69,45,22,70,RUST,None)
        bar(45,69,70,22,RUST,None)
        line([(32,103),(59,115),(80,105),(103,115),(127,103)],SEA,9)
    elif key == "oceanography":
        for y in [52,81,110]:
            line([(35,y),(56,y-10),(80,y),(103,y-10),(125,y)],ICE,6)
        line([(80,32),(80,115)],GOLD,5)
        for y in range(40,100,12):
            line([(80,y),(91,y)],GOLD,3)
        poly([(80,93),(94,117),(80,128),(66,117)],GOLD)
    else:
        raise ValueError(key)
    return tile


def parchment():
    rng = random.Random(305)
    width, height = 1536, 1024
    image = Image.new("RGB",(width,height),"#efdbab")
    d = ImageDraw.Draw(image,"RGBA")
    for i in range(180):
        x,y = rng.randrange(width),rng.randrange(height)
        r = rng.randrange(3,60)
        d.ellipse((x-r,y-r,x+r,y+r),(139,87,43,5))
    for i in range(21):
        d.line([(x,20+i*49+16*math.sin(x/90+i*.47)+10*math.cos(x/44))
                for x in range(0,width+8,8)],(118,84,48,21),2)
    for i in range(3):
        ridge=[(x,round(850+i*49+47*math.sin(x/90+i)+23*math.cos(x/30)+rng.randrange(10)))
               for x in range(0,width+8,8)]
        d.polygon(ridge+[(width,height),(0,height)],(89,84,57,31))
    for x in range(0,width,12):
        h = rng.randrange(30,118)
        for j in range(4):
            y=height-h+h*j/5
            r=h*(.12+j*.035)
            d.polygon([(x,y),(x-r,y+h*.42),(x+r,y+h*.42)],(49,68,51,60))
    for i in range(80):
        d.rectangle((i,i,width-i-1,height-i-1),outline=(99,51,22,round(105*(1-i/80)**3)))
    noise = Image.frombytes("L",image.size,bytes(rng.randrange(117,140) for _ in range(width*height)))
    return ImageChops.add(image,noise.convert("RGB"),offset=-128)


if __name__ == "__main__":
    keys = [key for _, group in GROUPS for key in group.split()]
    atlas = Image.new("RGBA",(SIZE*6,SIZE*math.ceil(len(keys)/6)))
    for color,group in GROUPS:
        for key in group.split():
            index=keys.index(key)
            atlas.paste(roundel(key,color),(index%6*SIZE,index//6*SIZE))
    atlas.save(DEST/"knowledge.png",optimize=True)
    (DEST/"knowledge.json").write_text(json.dumps(keys,indent=2)+"\n")
    parchment().save(DEST/"parchment.png",optimize=True)
