#include "ui/ui_helpers.h"
#include "core/character/player_character.h"
#include "ui/unit_art.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "ui/theme.h"

namespace deckbuilder {

namespace {

// 字体文件万一丢了（例如只拷了可执行文件），退回系统自带的中文字体，
// 文字仍然能显示。
#if defined(_WIN32)
constexpr char kFallbackFontName[] = "Microsoft YaHei";
#else
constexpr char kFallbackFontName[] = "Noto Sans CJK SC";
#endif

// 笔画小方块：平时是深墨色，正好是字帖要写的那一笔时变成泥金色。
const cocos2d::Color3B kStrokeBadgeColor(58, 52, 46);
const cocos2d::Color3B kStrokeBadgeText(226, 218, 198);
const cocos2d::Color3B kStrokeHighlightColor(236, 196, 84);
const cocos2d::Color3B kStrokeHighlightText(40, 30, 10);

// 面板至少这么大才画边；下划线、小标记这类细碎的色块不画。
constexpr float kMinBorderedSide = 36.0f;
// 面板影子的层数，以及影子整体往下偏多少像素。
constexpr int kShadowLayers = 4;
constexpr float kShadowDrop = 3.0f;

constexpr float kPi = 3.14159265f;

// 这段文字适不适合用毛笔字体。
// 毛笔字体里没有「→」（用 fontTools 对照游戏里的全部文字查过）；它的
// 数字是斜体，混在标题里不好认，所以带数字的标题也用楷体。
// 另一个缺的符号「·」在 MakeFontLabel 里换成字体里有的「•」。
bool TitleFontCovers(const std::string& text) {
  if (text.find("→") != std::string::npos) {
    return false;
  }
  return std::none_of(text.begin(), text.end(),
                      [](char c) { return c >= '0' && c <= '9'; });
}

std::string ReplaceAll(std::string text, const std::string& from,
                       const std::string& to) {
  for (std::size_t at = text.find(from); at != std::string::npos;
       at = text.find(from, at + to.size())) {
    text.replace(at, from.size(), to);
  }
  return text;
}

cocos2d::Label* MakeFontLabel(const char* font_file, const std::string& text,
                              float font_size, const cocos2d::Color3B& color,
                              float wrap_width) {
  const cocos2d::Size box(wrap_width, 0.0f);
  const bool brush = std::string(font_file) == theme::kTitleFont;
  auto* label = cocos2d::Label::createWithTTF(
      brush ? ReplaceAll(text, "·", "•") : text, font_file, font_size, box);
  if (label == nullptr) {
    label = cocos2d::Label::createWithSystemFont(text, kFallbackFontName,
                                                 font_size, box);
  }
  label->setAnchorPoint(cocos2d::Vec2::ANCHOR_BOTTOM_LEFT);
  label->setColor(color);
  return label;
}

cocos2d::Color4F ToColor4F(const cocos2d::Color3B& color, float alpha = 1.0f) {
  return cocos2d::Color4F(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f,
                          alpha);
}

// 圆角矩形的轮廓点，逆时针，从右下角的圆弧开始。
std::vector<cocos2d::Vec2> RoundedOutline(const cocos2d::Size& size,
                                          float radius) {
  const float r =
      std::max(0.0f, std::min(radius, std::min(size.width, size.height) / 2));
  constexpr int kSegments = 6;
  // 四个圆心，以及每段圆弧的起始角度。
  const cocos2d::Vec2 centers[4] = {
      cocos2d::Vec2(size.width - r, r),
      cocos2d::Vec2(size.width - r, size.height - r),
      cocos2d::Vec2(r, size.height - r), cocos2d::Vec2(r, r)};
  const float starts[4] = {-kPi / 2, 0.0f, kPi / 2, kPi};
  std::vector<cocos2d::Vec2> points;
  for (int corner = 0; corner < 4; ++corner) {
    for (int i = 0; i <= kSegments; ++i) {
      const float angle =
          starts[corner] + (kPi / 2) * static_cast<float>(i) / kSegments;
      points.emplace_back(centers[corner].x + r * std::cos(angle),
                          centers[corner].y + r * std::sin(angle));
    }
  }
  return points;
}

}  // namespace

cocos2d::Color3B Shade(const cocos2d::Color3B& color, int amount) {
  const auto clamp = [amount](int channel) {
    return static_cast<uint8_t>(std::max(0, std::min(255, channel + amount)));
  };
  return cocos2d::Color3B(clamp(color.r), clamp(color.g), clamp(color.b));
}

cocos2d::Label* MakeLabel(const std::string& text, float font_size,
                          const cocos2d::Color3B& color, float wrap_width) {
  // 会换行的是成段的说明文字，字再大也用楷体，读起来不费劲。
  const bool title = font_size >= theme::kTitleMinSize && wrap_width <= 0.0f &&
                     TitleFontCovers(text);
  return MakeFontLabel(title ? theme::kTitleFont : theme::kBodyFont, text,
                       font_size, color, wrap_width);
}

cocos2d::Label* MakeTitle(const std::string& text, float font_size,
                          const cocos2d::Color3B& color) {
  return MakeFontLabel(
      TitleFontCovers(text) ? theme::kTitleFont : theme::kBodyFont, text,
      font_size, color, 0.0f);
}

void FitLabelWidth(cocos2d::Label* label, float room) {
  const float width = label->getContentSize().width;
  if (width > room && width > 0.0f) {
    label->setScale(room / width);
  }
}

cocos2d::Node* MakeBackdrop() {
  auto* root = cocos2d::Node::create();
  // 从下往上由深到浅，像灯下的一张深色书桌。
  auto* gradient = cocos2d::LayerGradient::create(
      cocos2d::Color4B(theme::kDesk), cocos2d::Color4B(theme::kDeskGlow),
      cocos2d::Vec2(0.0f, 1.0f));
  gradient->setContentSize(cocos2d::Size(kScreenWidth, kScreenHeight));
  root->addChild(gradient);

  // 几团很淡的墨晕：每团由几个同心圆叠出来，越往里越深。
  auto* ink = cocos2d::DrawNode::create();
  const struct {
    float x, y, radius;
  } blots[] = {{1180.0f, 660.0f, 240.0f},
               {70.0f, 60.0f, 200.0f},
               {640.0f, 380.0f, 420.0f}};
  constexpr int kRings = 14;
  for (const auto& blot : blots) {
    for (int ring = 0; ring < kRings; ++ring) {
      const float radius =
          blot.radius * (1.0f - static_cast<float>(ring) / kRings);
      ink->drawSolidCircle(cocos2d::Vec2(blot.x, blot.y), radius, 0.0f, 64,
                           cocos2d::Color4F(0.0f, 0.0f, 0.0f, 0.018f));
    }
  }
  root->addChild(ink);

  // 灯光：屏幕上方正中一盏暖色的灯。一圈圈很淡的暖色叠起来，中心最亮；
  // 整团光慢慢地一胀一缩，像烛火在呼吸。
  auto* lamp = cocos2d::DrawNode::create();
  constexpr int kLampRings = 22;
  constexpr float kLampRadius = 620.0f;
  for (int ring = 0; ring < kLampRings; ++ring) {
    const float radius =
        kLampRadius * (1.0f - static_cast<float>(ring) / kLampRings);
    lamp->drawSolidCircle(cocos2d::Vec2::ZERO, radius, 0.0f, 72, 1.0f, 0.62f,
                          cocos2d::Color4F(1.0f, 0.72f, 0.42f, 0.009f));
  }
  lamp->setPosition(kScreenWidth / 2, kScreenHeight + 40.0f);
  lamp->runAction(cocos2d::RepeatForever::create(cocos2d::Sequence::create(
      cocos2d::EaseSineInOut::create(cocos2d::ScaleTo::create(3.2f, 1.07f)),
      cocos2d::EaseSineInOut::create(cocos2d::ScaleTo::create(3.2f, 1.0f)),
      nullptr)));
  root->addChild(lamp);

  // 暗角：左右两边和底边往里由黑渐变到透明，把视线收到中间。
  const struct {
    float x, y, width, height;
    cocos2d::Vec2 direction;
  } edges[] = {
      {0.0f, 0.0f, 300.0f, kScreenHeight, cocos2d::Vec2(1.0f, 0.0f)},
      {kScreenWidth - 300.0f, 0.0f, 300.0f, kScreenHeight,
       cocos2d::Vec2(-1.0f, 0.0f)},
      {0.0f, 0.0f, kScreenWidth, 220.0f, cocos2d::Vec2(0.0f, 1.0f)},
  };
  for (const auto& edge : edges) {
    auto* shade = cocos2d::LayerGradient::create(cocos2d::Color4B(0, 0, 0, 96),
                                                 cocos2d::Color4B(0, 0, 0, 0),
                                                 edge.direction);
    shade->setContentSize(cocos2d::Size(edge.width, edge.height));
    shade->setPosition(edge.x, edge.y);
    root->addChild(shade);
  }
  return root;
}

cocos2d::ui::Layout* MakeInputBox(const cocos2d::Size& size,
                                  cocos2d::Node** focus_rim) {
  const cocos2d::Color4F rim_color(0.84f, 0.70f, 0.38f, 1.0f);
  cocos2d::ui::Layout* box = MakePanel(size, cocos2d::Color3B(20, 20, 24));
  cocos2d::DrawNode* rim = cocos2d::DrawNode::create();
  rim->drawRect(cocos2d::Vec2(-2.0f, -2.0f),
                cocos2d::Vec2(size.width + 2.0f, size.height + 2.0f),
                rim_color);
  rim->drawRect(cocos2d::Vec2(-3.0f, -3.0f),
                cocos2d::Vec2(size.width + 3.0f, size.height + 3.0f),
                rim_color);
  box->addChild(rim);
  *focus_rim = rim;
  return box;
}

cocos2d::DrawNode* MakeRoundedBox(const cocos2d::Size& size, float radius,
                                  const cocos2d::Color4F& fill,
                                  float border_width,
                                  const cocos2d::Color4F& border) {
  auto* node = cocos2d::DrawNode::create();
  const std::vector<cocos2d::Vec2> outline = RoundedOutline(size, radius);
  node->drawPolygon(outline.data(), static_cast<int>(outline.size()), fill,
                    border_width, border);
  return node;
}

cocos2d::ui::Layout* MakePanel(const cocos2d::Size& size,
                               const cocos2d::Color3B& color) {
  auto* panel = cocos2d::ui::Layout::create();
  panel->setAnchorPoint(cocos2d::Vec2::ANCHOR_BOTTOM_LEFT);
  panel->setContentSize(size);
  panel->setBackGroundColorType(
      cocos2d::ui::Layout::BackGroundColorType::SOLID);
  panel->setBackGroundColor(color);

  const bool full_screen =
      size.width >= kScreenWidth && size.height >= kScreenHeight;
  if (!full_screen && size.width >= kMinBorderedSide &&
      size.height >= kMinBorderedSide) {
    // 面板下面的影子：几层越来越大的半透明黑块叠出一圈虚边，光从上面来，
    // 所以影子整体往下偏。画在底色下面（底色那一层的次序是 -2）。
    auto* shadow = cocos2d::DrawNode::create();
    for (int layer = 1; layer <= kShadowLayers; ++layer) {
      const float grow = static_cast<float>(layer);
      shadow->drawSolidRect(
          cocos2d::Vec2(-grow, -grow - kShadowDrop),
          cocos2d::Vec2(size.width + grow, size.height + grow - kShadowDrop),
          cocos2d::Color4F(0.0f, 0.0f, 0.0f, 0.07f));
    }
    panel->addChild(shadow, -3);

    // 受光：上半部分罩一层由亮到透明的光，下半部分由透明到暗。
    auto* lit = cocos2d::LayerGradient::create(
        cocos2d::Color4B(255, 240, 214, 26), cocos2d::Color4B(255, 240, 214, 0),
        cocos2d::Vec2(0.0f, -1.0f));
    lit->setContentSize(cocos2d::Size(size.width, size.height * 0.55f));
    lit->setPosition(0.0f, size.height * 0.45f);
    panel->addChild(lit);
    auto* dusk = cocos2d::LayerGradient::create(cocos2d::Color4B(0, 0, 0, 0),
                                                cocos2d::Color4B(0, 0, 0, 46),
                                                cocos2d::Vec2(0.0f, -1.0f));
    dusk->setContentSize(cocos2d::Size(size.width, size.height * 0.5f));
    panel->addChild(dusk);

    // 一圈细边：上边和左边亮一点，下边和右边暗一点，面板看起来有厚度。
    // 颜色是半透明的白和黑，所以面板之后换底色（选中、禁用）也合适。
    auto* edge = cocos2d::DrawNode::create();
    const cocos2d::Color4F light(1.0f, 1.0f, 1.0f, 0.16f);
    const cocos2d::Color4F dark(0.0f, 0.0f, 0.0f, 0.38f);
    const float w = size.width;
    const float h = size.height;
    edge->drawSegment(cocos2d::Vec2(0.5f, h - 0.5f),
                      cocos2d::Vec2(w - 0.5f, h - 0.5f), 0.5f, light);
    edge->drawSegment(cocos2d::Vec2(0.5f, 0.5f), cocos2d::Vec2(0.5f, h - 0.5f),
                      0.5f, light);
    edge->drawSegment(cocos2d::Vec2(0.5f, 0.5f), cocos2d::Vec2(w - 0.5f, 0.5f),
                      0.5f, dark);
    edge->drawSegment(cocos2d::Vec2(w - 0.5f, 0.5f),
                      cocos2d::Vec2(w - 0.5f, h - 0.5f), 0.5f, dark);
    panel->addChild(edge);
  }
  return panel;
}

// 冒险与练习战共用这部分。冒险额外在底部显示初始牌组。
void DrawCharacterChoice(cocos2d::ui::Layout* panel,
                         const PlayerCharacter& character) {
  const auto size = panel->getContentSize();
  const float top = size.height;
  auto* name = MakeTitle(character.name(), 32.0f);
  name->setPosition(18, top - 62);
  panel->addChild(name);
  auto* hp = MakeLabel("生命 " + std::to_string(character.max_hp()), 19.0f,
                       cocos2d::Color3B(246, 199, 149));
  hp->setPosition(20, top - 100);
  panel->addChild(hp);
  auto* art = MakeUnitArt(character.name(), 128.0f);
  if (art) {
    art->setPosition(size.width - 66, top - 136);
    panel->addChild(art);
  } else {
    auto* icon = MakeUnitIcon(character.name(), 76, theme::kGold);
    icon->setPosition(size.width - 104, top - 106);
    panel->addChild(icon);
  }
  auto* mechanic = MakeLabel(character.MechanicDescription(), 16.0f,
                             cocos2d::Color3B::WHITE, size.width - 32);
  mechanic->setAnchorPoint(cocos2d::Vec2::ANCHOR_TOP_LEFT);
  mechanic->setPosition(16, top - 142);
  panel->addChild(mechanic);
}

cocos2d::ui::Widget* PressedControl(cocos2d::Node* layer) {
  for (auto* child : layer->getChildren()) {
    auto* button = dynamic_cast<cocos2d::ui::Widget*>(child);
    if (button && button->isTouchEnabled() && button->isHighlighted())
      return button;
  }
  return nullptr;
}

void AddPressFeedback(cocos2d::ui::Layout* panel, cocos2d::Node* text) {
  using namespace cocos2d;
  using TouchType = ui::Widget::TouchEventType;
  const Size size = panel->getContentSize();
  if (size.width <= 4 || size.height <= 4) return;

  // 半透明暖色和短金线。底板始终固定，靠边按下也不会因动画而失去命中。
  auto* wash = LayerColor::create(Color4B(255, 222, 163, 0),
                                  size.width - 4, size.height - 4);
  wash->setPosition(2, 2);
  panel->addChild(wash, 20);
  auto* stroke = LayerColor::create(Color4B(246, 206, 124, 0),
                                    0.74f * size.width, 2);
  stroke->setIgnoreAnchorPointForPosition(false);
  stroke->setAnchorPoint(Vec2::ANCHOR_MIDDLE);
  stroke->setPosition(size.width * 0.5f, 4.0f);
  panel->addChild(stroke, 21);
  const float scale = text ? text->getScale() : 1.0f;
  panel->addTouchEventListener(
      [wash, stroke, text, scale, pressed = false](Ref* sender, TouchType type) mutable {
        auto* widget = static_cast<ui::Widget*>(sender);
        const bool down = type == TouchType::BEGAN ||
                          (type == TouchType::MOVED && widget->isHighlighted());
        if (down == pressed) return;
        pressed = down;
        wash->stopAllActions();
        stroke->stopAllActions();
        if (down) {
          wash->setOpacity(48);
          stroke->setOpacity(205);
          stroke->setScaleX(0.18f);
          stroke->runAction(EaseSineOut::create(ScaleTo::create(0.09f, 1, 1)));
        } else {
          const float time = type == TouchType::ENDED ? 0.15f : 0.06f;
          wash->runAction(FadeOut::create(time));
          stroke->runAction(FadeOut::create(time));
        }
        if (text) {
          text->stopActionByTag(8201);
          auto* settle = EaseSineOut::create(ScaleTo::create(
              down ? 0.055f : 0.10f, down ? scale * 0.94f : scale));
          settle->setTag(8201);
          text->runAction(settle);
        }
      });
}

cocos2d::ui::Layout* MakeButton(const std::string& text,
                                const cocos2d::Size& size,
                                const cocos2d::Color3B& color,
                                const std::function<void()>& on_click) {
  cocos2d::ui::Layout* button = MakePanel(size, color);
  // 内框：离边 4 像素的一圈细线，像匾额。
  if (size.width >= 80.0f && size.height >= 40.0f) {
    auto* frame = cocos2d::DrawNode::create();
    frame->drawRect(cocos2d::Vec2(4.0f, 4.0f),
                    cocos2d::Vec2(size.width - 4.0f, size.height - 4.0f),
                    cocos2d::Color4F(1.0f, 1.0f, 1.0f, 0.22f));
    button->addChild(frame);
  }
  // 按钮上的字用毛笔字体；太矮的按钮（数字键之类）字小一点。
  const float font_size = size.height >= 56.0f ? 28.0f : 24.0f;
  auto* label = MakeTitle(text, font_size);
  label->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  label->setPosition(size.width / 2, size.height / 2);
  FitLabelWidth(label, size.width - 16.0f);
  button->addChild(label);
  AddPressFeedback(button, label);
  button->setTouchEnabled(true);
  button->addClickEventListener(
      [on_click](cocos2d::Ref* /*sender*/) { on_click(); });
  return button;
}

cocos2d::Sprite* MakeJadePart(JadePart part, const cocos2d::Size& size) {
  auto* texture = cocos2d::Director::getInstance()->getTextureCache()->addImage(
      "images/jade_paper.png");
  if (!texture) return nullptr;
  const float unit = texture->getContentSize().width / 1254.0f;
  const auto source = part == JadePart::Orb
      ? cocos2d::Rect(40, 354, 532, 538)
      : cocos2d::Rect(624, 157, 597, 940);
  auto* sprite = cocos2d::Sprite::createWithTexture(texture, cocos2d::Rect(
      source.origin.x * unit, source.origin.y * unit,
      source.size.width * unit, source.size.height * unit));
  if (!sprite) return nullptr;
  sprite->setScale(size.width / sprite->getContentSize().width,
                   size.height / sprite->getContentSize().height);
  return sprite;
}

cocos2d::Node* MakeSeal(const std::string& text, float side,
                        const cocos2d::Color3B& color) {
  auto* seal = cocos2d::Node::create();
  seal->setContentSize(cocos2d::Size(side, side));
  seal->addChild(MakeRoundedBox(cocos2d::Size(side, side), side * 0.2f,
                                ToColor4F(color), 1.0f,
                                ToColor4F(Shade(color, -50))));
  // 印章里面再压一圈细白线。
  auto* inner = cocos2d::DrawNode::create();
  const float inset = side * 0.12f;
  inner->drawRect(cocos2d::Vec2(inset, inset),
                  cocos2d::Vec2(side - inset, side - inset),
                  cocos2d::Color4F(1.0f, 1.0f, 1.0f, 0.45f));
  seal->addChild(inner);
  // 汉字用毛笔字体；数字用楷体（毛笔字体的数字是斜的，1 看起来像一撇）。
  const cocos2d::Color3B white(255, 244, 228);
  cocos2d::Label* label =
      TitleFontCovers(text)
          ? MakeTitle(text, side * 0.72f, white)
          : MakeFontLabel(theme::kBodyFont, text, side * 0.8f, white, 0.0f);
  label->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  label->setPosition(side / 2, side / 2);
  seal->addChild(label);
  return seal;
}

cocos2d::Node* MakeHpBar(const cocos2d::Size& size, int hp, int max_hp,
                         int block) {
  auto* bar = cocos2d::Node::create();
  bar->setContentSize(size);
  const float radius = size.height / 2;
  bar->addChild(MakeRoundedBox(size, radius,
                               cocos2d::Color4F(0.0f, 0.0f, 0.0f, 0.55f), 1.0f,
                               cocos2d::Color4F(1.0f, 1.0f, 1.0f, 0.18f)));
  const float ratio =
      max_hp > 0
          ? std::max(0.0f, std::min(1.0f, static_cast<float>(hp) /
                                              static_cast<float>(max_hp)))
          : 0.0f;
  if (ratio > 0.0f) {
    // 太短的时候圆角会画坏，至少留出一个圆的宽度。
    const float width = std::max(size.height, size.width * ratio);
    bar->addChild(MakeRoundedBox(cocos2d::Size(width, size.height), radius,
                                 ToColor4F(theme::kCinnabar)));
    // 血条上沿的一道高光，看起来是鼓起来的。
    const cocos2d::Size gloss(width - size.height * 0.7f, size.height * 0.26f);
    if (gloss.width > 2.0f) {
      cocos2d::DrawNode* shine = MakeRoundedBox(
          gloss, gloss.height / 2, cocos2d::Color4F(1.0f, 1.0f, 1.0f, 0.22f));
      shine->setPosition(size.height * 0.35f, size.height * 0.58f);
      bar->addChild(shine);
    }
  }
  std::string text = std::to_string(hp) + " / " + std::to_string(max_hp);
  auto* label = MakeLabel(text, size.height * 0.78f);
  label->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  label->setPosition(size.width / 2, size.height / 2);
  bar->addChild(label);

  if (block > 0) {
    // 护盾：贴在血条右端外面的一块靛蓝小牌。
    cocos2d::Node* chip = MakeStatusChip("护盾 " + std::to_string(block),
                                         theme::kIndigo, size.height);
    chip->setPosition(size.width + 6.0f, 0.0f);
    bar->addChild(chip);
  }
  return bar;
}

cocos2d::Node* MakeStatusChip(const std::string& text,
                              const cocos2d::Color3B& color, float height) {
  auto* label = MakeLabel(text, height * 0.72f);
  const cocos2d::Size size(label->getContentSize().width + height * 0.8f,
                           height);
  auto* chip = cocos2d::Node::create();
  chip->setContentSize(size);
  chip->addChild(MakeRoundedBox(size, height * 0.3f, ToColor4F(color), 1.0f,
                                ToColor4F(Shade(color, 50), 0.8f)));
  label->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  label->setPosition(size.width / 2, size.height / 2);
  chip->addChild(label);
  return chip;
}

void SpawnFloatText(cocos2d::Node* parent, const std::string& text,
                    const cocos2d::Vec2& position,
                    const cocos2d::Color3B& color, float font_size,
                    float delay) {
  auto* label = MakeTitle(text, font_size, color);
  label->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  label->setPosition(position);
  // 深色描边，叠在任何底色上都看得清。
  label->enableOutline(cocos2d::Color4B(20, 16, 12, 255), 2);
  label->setScale(0.6f);
  label->setVisible(false);
  parent->addChild(label, 20);
  // 先弹出来，再一边上飘一边淡出，最后把自己从场景里拿掉。
  label->runAction(cocos2d::Sequence::create(
      cocos2d::DelayTime::create(delay), cocos2d::Show::create(),
      cocos2d::EaseBackOut::create(cocos2d::ScaleTo::create(0.16f, 1.0f)),
      cocos2d::Spawn::create(
          cocos2d::MoveBy::create(0.85f, cocos2d::Vec2(0.0f, 46.0f)),
          cocos2d::Sequence::create(cocos2d::DelayTime::create(0.4f),
                                    cocos2d::FadeOut::create(0.45f), nullptr),
          nullptr),
      cocos2d::RemoveSelf::create(), nullptr));
}

const char* TargetHint(TargetType type) {
  switch (type) {
    case TargetType::kSingleEnemy:
      return "目标：一个敌人";
    case TargetType::kAllEnemies:
      return "目标：全体敌人";
    case TargetType::kSelf:
      return "目标：自己";
    case TargetType::kAlly:
      return "目标：队友";
    case TargetType::kNone:
      return "";
  }
  return "";
}

std::string StrokeSequenceText(const std::vector<Stroke>& strokes) {
  std::string text;
  for (const Stroke stroke : strokes) {
    if (!text.empty()) {
      text += " ";
    }
    text += ToName(stroke);
  }
  return text;
}

cocos2d::ui::Layout* MakeStrokeBadge(Stroke stroke, float side,
                                     bool highlighted) {
  cocos2d::ui::Layout* badge =
      MakePanel(cocos2d::Size(side, side),
                highlighted ? kStrokeHighlightColor : kStrokeBadgeColor);
  auto* label =
      MakeTitle(ToName(stroke), side * 0.74f,
                highlighted ? kStrokeHighlightText : kStrokeBadgeText);
  label->setAnchorPoint(cocos2d::Vec2::ANCHOR_MIDDLE);
  label->setPosition(side / 2, side / 2);
  badge->addChild(label);
  return badge;
}

const char* CardTypeName(CardType type) {
  switch (type) {
    case CardType::kAttack:
      return "攻击";
    case CardType::kSkill:
      return "技能";
    case CardType::kStatus:
      return "废牌";
  }
  return "";
}

std::string FormatStatuses(int block, int poison, int strength, int daze,
                           int fracture) {
  std::string text;
  const auto append = [&text](const char* name, int stacks) {
    if (stacks <= 0) {
      return;
    }
    if (!text.empty()) {
      text += "  ";
    }
    text += std::string(name) + " " + std::to_string(stacks);
  };
  append("护盾", block);
  append("中毒", poison);
  append("蓄力", strength);
  append(ToName(StatusType::kDaze), daze);
  append(ToName(StatusType::kFracture), fracture);
  return text;
}

std::string FormatIntent(const Intent& intent, const BattleSnapshot& snapshot) {
  std::string text;
  const auto append = [&text](const std::string& part) {
    if (!text.empty()) {
      text += "，";
    }
    text += part;
  };
  if (intent.damage > 0) {
    std::string attack = "攻击 " + std::to_string(intent.damage);
    if (intent.hits > 1) {
      attack += "×" + std::to_string(intent.hits);
    }
    if (intent.target_player == kNoTarget) {
      attack += " → 全体";
    } else if (intent.target_player >= 0 &&
               static_cast<std::size_t>(intent.target_player) <
                   snapshot.players.size()) {
      attack +=
          " → " +
          snapshot.players[static_cast<std::size_t>(intent.target_player)].name;
    }
    append(attack);
  }
  if (intent.block > 0) {
    append("护盾 " + std::to_string(intent.block));
  }
  if (intent.strength > 0) {
    append("蓄力 " + std::to_string(intent.strength));
  }
  if (intent.debuff_stacks > 0) {
    append(std::string("施加") + ToName(intent.debuff) + " " +
           std::to_string(intent.debuff_stacks));
  }
  if (!intent.special.empty()) {
    append(intent.special);
  }
  return text;
}

}  // namespace deckbuilder
