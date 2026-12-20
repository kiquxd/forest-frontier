#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "adventure.hpp"
#include "raylib.h"
#include "render.hpp"
#include "world.hpp"

namespace frontier {
namespace {
constexpr int kWidth = 48;
constexpr int kHeight = 64;
constexpr Color kInk{33, 32, 41, 255};
constexpr Color kLeather{106, 59, 46, 255};
constexpr Color kSaddle{182, 99, 53, 255};
constexpr Color kGold{255, 201, 87, 255};
constexpr Color kIvory{255, 236, 190, 255};
constexpr Color kSteel{143, 183, 193, 255};
constexpr Color kRuby{190, 53, 53, 255};

enum class Hat {
  kHair,
  kBrim,
  kCap,
  kHelmet,
  kKnit,
  kTurban,
  kPeaked,
  kHood,
  kFlat
};
enum class Kit {
  kPouch,
  kApron,
  kPack,
  kScroll,
  kBottle,
  kRope,
  kMedic,
  kLens
};
struct Dress {
  std::string_view skill;
  unsigned coat;
  unsigned trim;
  Hat hat;
  Kit kit;
};
constexpr Dress kDresses[] = {
    {"workbench", 0x327586, 0xe3aa64, Hat::kCap, Kit::kApron},
    {"farming", 0x527b44, 0xf5c766, Hat::kBrim, Kit::kPouch},
    {"forge", 0x5b5261, 0xe17142, Hat::kHair, Kit::kApron},
    {"tailor", 0x933f66, 0xffcb98, Hat::kTurban, Kit::kPouch},
    {"alchemy", 0x336b61, 0xb7e462, Hat::kHood, Kit::kBottle},
    {"shipyard", 0x315377, 0xf29451, Hat::kKnit, Kit::kApron},
    {"school", 0x61477d, 0xf1c372, Hat::kFlat, Kit::kScroll},
    {"guide", 0x317770, 0xffc76a, Hat::kBrim, Kit::kRope},
    {"porter", 0xa34b34, 0xeac09b, Hat::kTurban, Kit::kPack},
    {"weather", 0x55688e, 0xb0e9ed, Hat::kHood, Kit::kLens},
    {"rescue", 0xc94335, 0xf5e6ca, Hat::kHelmet, Kit::kMedic},
    {"reporter", 0x65543e, 0xcdb283, Hat::kCap, Kit::kScroll},
    {"geology", 0x996332, 0x90daca, Hat::kBrim, Kit::kLens},
    {"mining", 0x465269, 0xe9aa3f, Hat::kHelmet, Kit::kPack},
    {"climber", 0xcb6236, 0x8dd3e4, Hat::kKnit, Kit::kRope},
    {"captain", 0x28466b, 0xffda73, Hat::kPeaked, Kit::kPouch},
    {"sailor", 0x436a9b, 0xf4eee2, Hat::kFlat, Kit::kRope},
    {"docker", 0x805241, 0xec7543, Hat::kKnit, Kit::kPack},
    {"navigator", 0x2d687e, 0xf7cb84, Hat::kPeaked, Kit::kLens},
    {"cartographer", 0x746746, 0xf2da9e, Hat::kBrim, Kit::kScroll},
    {"naturalist", 0x527953, 0xd4e591, Hat::kCap, Kit::kBottle},
    {"ship_doctor", 0xdad7b9, 0xc2403c, Hat::kPeaked, Kit::kMedic},
    {"ship_carpenter", 0x327579, 0xe6bc72, Hat::kFlat, Kit::kApron},
};
Color Paint(unsigned rgb) {
  return GetColor((rgb << 8) | 255);
}
Color Shade(Color color, float amount = -.32f) {
  return ColorBrightness(color, amount);
}

// Draw in the same local coordinates for every pose. The face is seeded
// independently of the profession so changing clothes never rerolls it.
struct Painter {
  Image& image;
  int left;
  int lift;
  void Box(int x, int y, int w, int h, Color color) const {
    ImageDrawRectangle(&image, left + x, y - lift, w, h, color);
  }
  void Dot(int x, int y, int r, Color color) const {
    ImageDrawCircle(&image, left + x, y - lift, r, color);
  }
  void Line(int x, int y, int u, int v, Color color) const {
    ImageDrawLine(&image, left + x, y - lift, left + u, v - lift, color);
  }
};

void Head(const Painter& p, uint64_t id, Color skin, Color coat, Color trim,
          const Dress& dress) {
  constexpr std::array kHair{0x523330u, 0x993f24u, 0xd69043u, 0x352c36u,
                             0xa9a09bu, 0x633f32u, 0x33262au};
  const Color hair = Paint(kHair[(id >> 9) % kHair.size()]);
  const int cut = (id >> 16) % 6;
  const bool beard = (id >> 22) % 4 == 0;
  p.Dot(23, 19, 14, kInk);
  p.Dot(23, 19, 13, Shade(hair));
  if (dress.hat == Hat::kTurban || dress.hat == Hat::kHood) {
    p.Dot(22, 18, 16, Shade(coat));
    p.Dot(22, 18, 15, coat);
  }
  if (cut == 1 || cut == 4) {
    p.Dot(12, 13, 7, kInk);
    p.Dot(12, 13, 6, hair);
    p.Dot(11, 11, 3, Shade(hair, .24f));
  }
  p.Dot(14, 24, 4, kInk);
  p.Dot(14, 24, 3, skin);
  p.Dot(14, 24, 1, Shade(skin));
  p.Dot(26, 22, 11, Shade(skin));
  p.Dot(26, 21, 10, skin);
  p.Box(19, 22, 17, 7, skin);
  p.Box(22, 28, 12, 3, skin);
  p.Box(21, 17, 10, 2, Shade(skin, .16f));
  p.Box(36, 24, 2, 3, Shade(skin));
  p.Box(29, 25, 2, 2, Shade(skin, -.21f));
  p.Box(18, 26, 4, 2, ColorTint(skin, {253, 188, 170, 255}));
  for (int x : {22, 32}) {
    p.Box(x - 2, 20, 5, 1, Shade(hair, -.5f));
    p.Box(x - 1, 22, 3, 4, kInk);
    p.Box(x, 22, 1, 1, kIvory);
    if (dress.skill == "school" || dress.skill == "navigator" ||
        dress.skill == "reporter") {
      ImageDrawCircleLines(&p.image, p.left + x, 24 - p.lift, 4, kLeather);
      p.Box(26, 23, 3, 1, kLeather);
    }
  }
  if (beard) {
    p.Box(17, 26, 3, 5, hair);
    p.Box(19, 29, 17, 4, Shade(hair));
    p.Box(22, 32, 11, 3, hair);
    p.Box(24, 28, 10, 2, hair);
  }
  p.Box(26, 29, 5, 1, beard ? kIvory : Shade(skin, -.48f));
  p.Dot(17, 16, 5, hair);
  p.Box(15, 16, 4, 7, hair);
  if (cut == 2 || cut == 4) {
    p.Box(11, 24, 5, 11, Shade(hair));
    p.Box(12, 31, 3, 3, kGold);
  }
  for (int i = 0; i < 5; ++i) {
    const int y = 11 + ((cut == 3 ? 4 - i : i) + cut) % 3;
    p.Dot(17 + 4 * i, y, cut == 5 ? 3 : 5, hair);
    p.Box(15 + i * 4, y - 3, 3, 2, Shade(hair, .25f));
  }
  if (cut == 1 || cut == 5) {
    p.Box(13, 26, 2, 3, kGold);
  }
  switch (dress.hat) {
    case Hat::kHair:
      if (dress.skill == "forge") {
        p.Box(10, 13, 27, 4, kLeather);
        for (int x : {21, 32}) {
          p.Dot(x, 15, 5, kInk);
          p.Dot(x, 15, 4, kSaddle);
          p.Dot(x, 15, 3, kSteel);
          p.Box(x - 2, 13, 2, 2, kIvory);
        }
      }
      break;
    case Hat::kBrim:
      p.Box(12, 6, 24, 11, kInk);
      p.Box(15, 4, 18, 4, kInk);
      p.Box(13, 7, 22, 9, trim);
      p.Box(16, 5, 16, 4, trim);
      p.Box(16, 6, 10, 2, kIvory);
      p.Box(13, 11, 22, 4, coat);
      p.Box(3, 14, 42, 4, kInk);
      p.Box(5, 14, 38, 3, Shade(trim));
      p.Box(4, 14, 35, 2, trim);
      p.Line(13, 12, 8, 5, kGold);
      p.Line(12, 10, 13, 5, kIvory);
      break;
    case Hat::kHelmet:
    case Hat::kKnit:
    case Hat::kCap:
      p.Box(10, 9, 27, 6, kInk);
      p.Box(13, 5, 21, 6, kInk);
      p.Box(17, 3, 13, 5, kInk);
      p.Box(11, 10, 25, 5, trim);
      p.Box(14, 6, 19, 7, trim);
      p.Box(18, 4, 11, 4, trim);
      for (int x = 15; x < 34; x += 5) {
        p.Box(x, 8, 2, 5, Shade(trim, .24f));
      }
      p.Box(9, 13, 29, 5, Shade(trim));
      p.Box(10, 13, 27, 2, coat);
      if (dress.hat == Hat::kKnit) {
        p.Dot(18, 5, 4, coat);
      } else {
        p.Box(22, 15, 20, 3, kInk);
        p.Box(19, 14, 22, 2, coat);
      }
      if (dress.hat == Hat::kHelmet) {
        p.Dot(29, 12, 5, kInk);
        p.Dot(29, 12, 4, kGold);
        p.Dot(29, 11, 3, kIvory);
      }
      if (dress.skill == "reporter") {
        p.Box(14, 9, 8, 6, kIvory);
        p.Box(15, 11, 6, 1, kInk);
      }
      break;
    case Hat::kPeaked:
    case Hat::kFlat:
      p.Box(9, 7, 29, 10, kInk);
      p.Box(6, 7, 35, 5, kInk);
      p.Box(8, 7, 31, 4, dress.hat == Hat::kPeaked ? kIvory : coat);
      p.Box(12, 5, 24, 4, dress.hat == Hat::kPeaked ? kIvory : coat);
      p.Box(10, 12, 27, 2, trim);
      p.Box(19, 15, 22, 3, kInk);
      p.Dot(27, 11, 3, kGold);
      p.Box(26, 10, 2, 2, coat);
      if (dress.skill == "school") {
        p.Line(8, 9, 6, 21, kGold);
        p.Box(5, 20, 3, 5, kGold);
      }
      break;
    case Hat::kTurban:
    case Hat::kHood:
      p.Box(13, 7, 20, 7, coat);
      p.Box(17, 4, 12, 4, coat);
      p.Box(8, 16, 9, 16, coat);
      p.Line(10, 15, 20, 5, trim);
      p.Line(12, 17, 32, 8, trim);
      if (dress.hat == Hat::kTurban) {
        p.Box(9, 14, 29, 3, trim);
        p.Dot(28, 14, 3, kGold);
      } else {
        p.Line(10, 28, 12, 17, trim);
        p.Line(33, 9, 38, 17, trim);
      }
      break;
  }
}

void DrawPose(const Painter& p, uint64_t id, const Dress& dress, int stride) {
  constexpr std::array kFaces{0xffcd94u, 0xd88c62u, 0xa96850u,
                              0xefaf7bu, 0x94563du, 0xffd5aau};
  const Color skin = Paint(kFaces[(id >> 4) % kFaces.size()]);
  const auto coat = Paint(dress.coat), trim = Paint(dress.trim);
  for (int side : {-1, 1}) {
    int step = side * stride;
    int x = 23 + side * 6 + step;
    int y = 57 + p.lift - (step < 0 ? 2 : 0);
    p.Box(x - 4, 46, 9, y - 41, kInk);
    p.Box(x - 3, 48, 6, 9, Shade(coat, -.52f));
    p.Box(x - 4, y, 11, 6, kInk);
    p.Box(x - 3, y, 8, 4, kLeather);
    p.Box(x - 3, y, 6, 1, kSaddle);
    p.Box(x + 2, y + 2, 4, 2, Shade(kLeather, .1f));
  }
  if (dress.kit == Kit::kPack || dress.kit == Kit::kScroll) {
    p.Box(3, 28, 14, 23, kInk);
    p.Box(4, 29, 12, 20, kLeather);
    p.Box(4, 30, 11, 7, kSaddle);
    p.Box(8, 32, 3, 8, kGold);
    p.Box(2, 26, 15, 6, dress.kit == Kit::kScroll ? kIvory : trim);
    p.Box(6, 26, 2, 6, kLeather);
  }
  for (int side : {-1, 1}) {
    const int hand = 24 + side * 13 - side * stride;
    p.Dot(24 + side * 10, 37, 6, kInk);
    p.Dot(24 + side * 10, 37, 5, Shade(coat));
    p.Box(hand - 4, 37, 8, 12, kInk);
    p.Box(hand - 3, 37, 6, 9, coat);
    p.Box(hand - 3, 44, 6, 2, trim);
    p.Dot(hand, 49, 4, kInk);
    p.Dot(hand, 49, 3, skin);
  }
  p.Box(13, 32, 22, 21, kInk);
  p.Box(14, 33, 20, 18, Shade(coat));
  p.Box(15, 33, 15, 17, coat);
  p.Box(16, 36, 3, 11, Shade(coat, .18f));
  p.Box(14, 49, 20, 2, trim);
  if (dress.kit == Kit::kApron) {
    p.Box(18, 34, 14, 18, kLeather);
    p.Box(19, 37, 11, 11, kSaddle);
    p.Box(21, 39, 7, 4, kLeather);
    p.Box(22, 36, 2, 5, kSteel);
  }
  p.Box(13, 44, 22, 4, Shade(kLeather));
  p.Box(23, 44, 6, 4, kGold);
  p.Box(25, 45, 3, 2, kLeather);
  for (int i = 0; i < 15; ++i) {
    p.Box(30 - i, 32 + i, 3, 2, kLeather);
    p.Box(30 - i, 32 + i, 1, 1, kSaddle);
  }
  p.Box(12, 43, 10, 9, kInk);
  p.Box(13, 44, 8, 7, kLeather);
  p.Box(13, 44, 8, 4, kSaddle);
  p.Box(16, 47, 2, 2, kGold);
  if (dress.kit == Kit::kRope) {
    for (int r : {6, 4}) {
      ImageDrawCircleLines(&p.image, p.left + 15, 45 - p.lift, r, kGold);
    }
    p.Box(11, 44, 2, 11, kGold);
  } else if (dress.kit == Kit::kMedic) {
    p.Box(12, 42, 11, 10, kIvory);
    p.Box(16, 43, 3, 8, kRuby);
    p.Box(14, 46, 7, 2, kRuby);
  } else if (dress.kit == Kit::kBottle) {
    p.Dot(15, 47, 5, kInk);
    p.Dot(15, 47, 4, trim);
    p.Box(13, 40, 4, 5, kSteel);
    p.Box(13, 45, 2, 2, kIvory);
  } else if (dress.kit == Kit::kLens) {
    p.Dot(17, 44, 6, kGold);
    p.Dot(17, 44, 5, kInk);
    p.Dot(17, 44, 4, kSteel);
    p.Box(15, 41, 3, 2, kIvory);
  }
  p.Box(13, 30, 21, 5, Shade(trim));
  p.Box(15, 32, 18, 3, trim);
  p.Box(29, 34, 4, 7, trim);
  p.Box(30, 35, 2, 2, kIvory);
  Head(p, id, skin, coat, trim, dress);
}
Dress Clothes(uint64_t id, std::string_view skill) {
  constexpr std::array kCoats{0x388b79u, 0xb94f3bu, 0x526fa1u, 0x975080u,
                              0xad6c37u, 0x698743u, 0x27758du};
  constexpr std::array kScarves{0xffca65u, 0xeb7650u, 0xa9e0dbu, 0xf9e4b7u};
  for (const auto& option : kDresses) {
    if (option.skill == skill) {
      return option;
    }
  }
  return {"", kCoats[id % kCoats.size()], kScarves[(id >> 29) % 4], Hat::kHair,
          Kit::kPouch};
}
uint64_t AppearanceSeed(int npc) {
  return Hash(static_cast<uint64_t>(npc) + 0x752d);
}
void Upload(Texture2D& texture, Image image) {
  if (texture.id) {
    UpdateTexture(texture, image.data);
  } else {
    texture = LoadTextureFromImage(image);
  }
  UnloadImage(image);
}
}  // namespace

Texture2D Renderer::LookThumbnail(int npc, const std::string& skin) {
  // Only the open resident sheet needs thumbnails. Reuse one cell per
  // profession instead of allocating every combination for every person.
  auto& preview = look_previews_[skin];
  if (!preview.texture.id || preview.npc != npc) {
    const auto id = AppearanceSeed(npc);
    auto image = GenImageColor(kWidth, kHeight, BLANK);
    DrawPose({image, 0, 0}, id, Clothes(id, skin), 0);
    Upload(preview.texture, image);
    preview.npc = npc;
  }
  return preview.texture;
}

Texture2D Renderer::ResidentStrip(const Save& save, int npc) {
  const auto* resident = GetCitizen(save, npc);
  const std::string_view skill =
      resident ? std::string_view(resident->skin) : std::string_view{};
  auto& art = resident_art_[npc];
  if (art.strip.id && art.skin == skill) {
    return art.strip;
  }
  const uint64_t id = AppearanceSeed(npc);
  const auto dress = Clothes(id, skill);
  // Idle, four walking poses and a circular bust share one texture per
  // visible identity. Replace its pixels only when the chosen look changes.
  Image image = GenImageColor(kWidth * 6, kHeight, BLANK);
  constexpr std::array kStride{0, -3, 0, 3, 0};
  for (int i = 0; i < 5; ++i) {
    DrawPose({image, i * kWidth, i == 2 || i == 4 ? 2 : 0}, id, dress,
             kStride[i]);
  }
  auto* pixels = static_cast<Color*>(image.data);
  for (int y = 2; y < 42; ++y) {
    for (int x = 4; x < 44; ++x) {
      const float dx = x - 23.5f, dy = y - 21.5f;
      if (dx * dx + dy * dy <= 400) {
        const int offset = y * image.width + x;
        pixels[offset + 5 * kWidth] = pixels[offset];
      }
    }
  }
  Upload(art.strip, image);
  art.skin = skill;
  return art.strip;
}

void Renderer::DrawResident(const Save& save, int npc, Vec feet, int frame,
                            bool flip, Color tint, float height) {
  const float width = height * kWidth / kHeight;
  DrawTexturePro(ResidentStrip(save, npc),
                 {float(frame * kWidth), 0,
                  flip ? -float(kWidth) : float(kWidth), kHeight},
                 {feet.x, feet.y, width, height}, {width * .5f, height}, 0,
                 tint);
}
}  // namespace frontier
