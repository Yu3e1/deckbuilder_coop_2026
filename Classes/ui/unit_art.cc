#include "ui/unit_art.h"

#include <algorithm>
#include "ui/theme.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {

namespace {

// 大图文件是 512 × 512 的，人物在正中间，占 384 × 512。
constexpr float kArtFileSide = 512.0f;
constexpr float kArtWidth = 384.0f;

// 单位的名字 → 图片文件名（不含扩展名）。文件名只用英文字母，
// 放在中文路径的电脑上也不会出问题。
const struct {
  const char* name;
  const char* file;
} kArtFiles[] = {
    {"砚卫", "yanwei"},      {"蚀师", "shishi"},
    {"纸魅", "zhimei"},      {"墨蠹", "modu"},
    {"书蠹", "shudu"},       {"封条", "fengtiao"},
    {"拓影", "tuoying"},     {"砚傀", "yankui"},
    {"残卷灵", "canjuanling"}, {"墨滴", "modi"},
    {"墨潭", "motan"},       {"禁书", "jinshu"},
    {"蠹母", "jingyingdumu"}, {"无字碑", "wuzibei"},
    {"渊影", "yuanying"},    {"刻印师", "keyinshi"},
    {"错简之主", "cuojian"},  {"执灯人", "zhidengren"},
    {"衔月鲤", "xianyueli"},
};

// 图片的路径。suffix 是文件名后面接的部分：大图为空，头像是 "_icon"。
// 表里没有这个单位，或者文件不在时返回空字符串。
std::string ArtPath(const std::string& name, const char* suffix) {
  const std::string base = UnitBaseName(name);
  for (const auto& entry : kArtFiles) {
    if (base == entry.name) {
      const std::string path =
          std::string("images/units/") + entry.file + suffix + ".png";
      return cocos2d::FileUtils::getInstance()->isFileExist(path) ? path : "";
    }
  }
  return "";
}

// 读入图片并打开多级纹理：图片比显示的尺寸大不少，缩小显示时这样才不会
// 发虚、闪烁。同一张图只在第一次读入时做一次。
cocos2d::Texture2D* LoadTexture(const std::string& path) {
  auto* cache = cocos2d::Director::getInstance()->getTextureCache();
  cocos2d::Texture2D* texture = cache->getTextureForKey(path);
  if (texture != nullptr) {
    return texture;
  }
  texture = cache->addImage(path);
  if (texture == nullptr) {
    return nullptr;
  }
  const int wide = texture->getPixelsWide();
  const int high = texture->getPixelsHigh();
  const bool power_of_two =
      wide > 0 && high > 0 && (wide & (wide - 1)) == 0 &&
      (high & (high - 1)) == 0;
  if (power_of_two) {
    texture->generateMipmap();
    texture->setTexParameters(cocos2d::Texture2D::TexParams(
        cocos2d::backend::SamplerFilter::LINEAR,
        cocos2d::backend::SamplerFilter::LINEAR_MIPMAP_LINEAR,
        cocos2d::backend::SamplerAddressMode::CLAMP_TO_EDGE,
        cocos2d::backend::SamplerAddressMode::CLAMP_TO_EDGE));
  }
  return texture;
}

cocos2d::Color4F ToColor4F(const cocos2d::Color3B& color, float alpha = 1.0f) {
  return cocos2d::Color4F(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f,
                          alpha);
}

// 名字的第一个字（UTF-8）。
std::string FirstChar(const std::string& text) {
  if (text.empty()) {
    return "？";
  }
  const unsigned char lead = static_cast<unsigned char>(text[0]);
  std::size_t length = 1;
  if (lead >= 0xF0) {
    length = 4;
  } else if (lead >= 0xE0) {
    length = 3;
  } else if (lead >= 0xC0) {
    length = 2;
  }
  return text.substr(0, length);
}

}  // namespace

std::string UnitBaseName(const std::string& name) {
  std::string base = name;
  const std::size_t space = base.find(' ');
  if (space != std::string::npos) {
    base = base.substr(0, space);
  }
  const std::size_t bracket = base.find("（");
  if (bracket != std::string::npos) {
    base = base.substr(0, bracket);
  }
  return base;
}

bool HasUnitArt(const std::string& name) { return !ArtPath(name, "").empty(); }

cocos2d::Sprite* MakeUnitArt(const std::string& name, float height) {
  const std::string path = ArtPath(name, "");
  if (path.empty()) {
    return nullptr;
  }
  cocos2d::Texture2D* texture = LoadTexture(path);
  if (texture == nullptr) {
    return nullptr;
  }
  const cocos2d::Size file = texture->getContentSize();
  // 方形图集保留中央画幅，独立竖幅按原比例显示。
  const float width = std::min(file.width, file.height * kArtWidth / kArtFileSide);
  auto* sprite = cocos2d::Sprite::createWithTexture(
      texture, cocos2d::Rect((file.width - width) / 2, 0.0f,
                             width, file.height));
  if (sprite == nullptr) {
    return nullptr;
  }
  sprite->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE_BOTTOM);
  sprite->setScale(height / file.height);
  return sprite;
}

cocos2d::Node* MakeUnitIcon(const std::string& name, float side,
                            const cocos2d::Color3B& rim) {
  auto* node = cocos2d::Node::create();
  node->setContentSize(cocos2d::Size(side, side));
  const cocos2d::Vec2 center(side / 2, side / 2);
  const float r = side / 2;

  auto* back = cocos2d::DrawNode::create();
  back->drawSolidCircle(center + cocos2d::Vec2(0.0f, -1.5f), r, 0.0f, 40,
                        cocos2d::Color4F(0.0f, 0.0f, 0.0f, 0.4f));
  back->drawSolidCircle(center, r, 0.0f, 40, ToColor4F(Shade(rim, -40)));
  back->drawSolidCircle(center, r * 0.95f, 0.0f, 40, ToColor4F(rim));
  back->drawSolidCircle(center, r * 0.87f, 0.0f, 40,
                        ToColor4F(cocos2d::Color3B(20, 18, 17)));
  node->addChild(back);

  // 竖幅共用同一张纹理，头像只显示头冠和面部。
  const auto base = UnitBaseName(name);
  struct Portrait {
    const char* name;
    float left;
    float top;
    float side;
  };
  // 头像从竖幅中裁出。横坐标和边长相对原图宽度，纵坐标相对原图高度。
  static const Portrait portraits[] = {
      {"刻印师", 0.19f, 0.0f, 0.46f},
      {"错简之主", 0.25f, 0.045f, 0.52f},
      {"执灯人", 0.245f, 0.0f, 0.40f},
      {"衔月鲤", 0.045f, 0.04f, 0.59f}};
  for (const auto& area : portraits) {
    if (base != area.name) continue;
    const auto full = ArtPath(name, "");
    auto* portrait = full.empty() ? nullptr : LoadTexture(full);
    if (portrait) {
      const auto size = portrait->getContentSize();
      const float crop = size.width * area.side;
      const cocos2d::Rect rect(size.width * area.left, size.height * area.top,
                               crop, crop);
      auto* face = cocos2d::Sprite::createWithTexture(portrait, rect);
      auto* stencil = cocos2d::DrawNode::create();
      stencil->drawSolidCircle(center, r * 0.87f, 0, 48, cocos2d::Color4F::WHITE);
      auto* mask = cocos2d::ClippingNode::create(stencil);
      face->setPosition(center);
      face->setScale(side * 0.87f / crop);
      mask->addChild(face);
      node->addChild(mask);
      return node;
    }
  }
  const std::string path = ArtPath(name, "_icon");
  cocos2d::Texture2D* texture = path.empty() ? nullptr : LoadTexture(path);
  if (texture != nullptr) {
    auto* sprite = cocos2d::Sprite::createWithTexture(texture);
    sprite->setPosition(center);
    sprite->setScale(side * 0.87f / texture->getContentSize().width);
    node->addChild(sprite);
  } else {
    auto* glyph = MakeTitle(FirstChar(UnitBaseName(name)), side * 0.52f,
                            theme::kPaper);
    glyph->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
    glyph->setPosition(center);
    node->addChild(glyph);
  }
  return node;
}

}  // namespace deckbuilder
