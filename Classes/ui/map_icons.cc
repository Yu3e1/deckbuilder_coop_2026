#include "ui/map_icons.h"

#include "ui/theme.h"
#include "ui/ui_helpers.h"

namespace deckbuilder {

namespace {

const cocos2d::Color3B kFlame(214, 104, 44);
const cocos2d::Color3B kWood(86, 58, 38);

cocos2d::Color4F ToColor4F(const cocos2d::Color3B& color, float alpha) {
  return cocos2d::Color4F(color.r / 255.0f, color.g / 255.0f, color.b / 255.0f,
                          alpha);
}

// 画图标用的小画笔：坐标按 28 × 28 的格子写，格子的中心是图标的中心。
class Pen {
 public:
  Pen(cocos2d::DrawNode* draw, float size, float strength)
      : draw_(draw), unit_(size / 28.0f), strength_(strength) {}

  cocos2d::Vec2 At(float x, float y) const {
    return cocos2d::Vec2((x - 14.0f) * unit_, (y - 14.0f) * unit_);
  }
  cocos2d::Color4F Color(const cocos2d::Color3B& color) const {
    return ToColor4F(color, strength_);
  }

  // 一条两头圆的粗线，width 是线宽（格子单位）。
  void Line(float x1, float y1, float x2, float y2, float width,
            const cocos2d::Color3B& color) const {
    draw_->drawSegment(At(x1, y1), At(x2, y2), width * unit_ / 2, Color(color));
  }
  void Dot(float x, float y, float radius,
           const cocos2d::Color3B& color) const {
    draw_->drawSolidCircle(At(x, y), radius * unit_, 0.0f, 16, Color(color));
  }
  // 实心的凸多边形，points 是 x、y 交替排列的格子坐标。
  void Fill(const float* points, int count,
            const cocos2d::Color3B& color) const {
    cocos2d::Vec2 verts[8];
    for (int i = 0; i < count && i < 8; ++i) {
      verts[i] = At(points[i * 2], points[i * 2 + 1]);
    }
    const cocos2d::Color4F fill = Color(color);
    draw_->drawPolygon(verts, count, fill, 0.0f, fill);
  }

 private:
  cocos2d::DrawNode* draw_;
  float unit_;
  float strength_;
};

// 普通战：一支斜着的毛笔，笔尖朝右下，旁边滴了一点墨。
void DrawBrush(const Pen& pen) {
  pen.Line(5.5f, 24.5f, 15.5f, 12.5f, 2.4f, kWood);
  pen.Line(14.4f, 13.8f, 15.9f, 12.0f, 3.8f, theme::kInk);
  const float tip[] = {14.15f, 10.46f, 17.85f, 13.54f, 20.56f, 10.58f,
                       22.7f,  3.9f,   16.56f, 7.26f};
  pen.Fill(tip, 5, theme::kInk);
  pen.Dot(8.0f, 6.0f, 1.7f, theme::kInk);
}

// 精英战：一张带角的墨面具，眼睛和嘴留白。
void DrawMask(const Pen& pen) {
  const float face[] = {6.5f, 19.0f, 21.5f, 19.0f, 22.0f,
                        11.0f, 14.0f, 3.5f, 6.0f,  11.0f};
  pen.Fill(face, 5, theme::kInk);
  const float left_horn[] = {6.5f, 19.0f, 10.5f, 19.0f, 3.5f, 26.5f};
  pen.Fill(left_horn, 3, theme::kInk);
  const float right_horn[] = {21.5f, 19.0f, 17.5f, 19.0f, 24.5f, 26.5f};
  pen.Fill(right_horn, 3, theme::kInk);
  const float left_eye[] = {8.5f, 15.0f, 12.8f, 13.0f, 9.0f, 12.4f};
  pen.Fill(left_eye, 3, theme::kPaper);
  const float right_eye[] = {19.5f, 15.0f, 15.2f, 13.0f, 19.0f, 12.4f};
  pen.Fill(right_eye, 3, theme::kPaper);
  pen.Line(11.2f, 8.2f, 16.8f, 8.2f, 1.2f, theme::kPaper);
}

// 奇遇：一个毛笔写的问号。
void DrawQuestion(const Pen& pen) {
  const float hook[][2] = {{9.0f, 19.5f},  {9.8f, 22.8f},  {12.5f, 25.0f},
                           {15.8f, 25.0f}, {18.5f, 22.8f}, {19.0f, 19.5f},
                           {17.5f, 16.5f}, {14.5f, 14.0f}, {14.0f, 10.5f}};
  const int count = static_cast<int>(sizeof(hook) / sizeof(hook[0]));
  for (int i = 0; i + 1 < count; ++i) {
    pen.Line(hook[i][0], hook[i][1], hook[i + 1][0], hook[i + 1][1], 3.0f,
             theme::kInk);
  }
  pen.Dot(14.0f, 5.2f, 2.0f, theme::kInk);
}

// 墨坊：一块竖着的墨锭，上面有描金的边和字。
void DrawInkStick(const Pen& pen) {
  const float body[] = {9.0f, 3.5f, 19.0f, 3.5f, 19.0f, 24.5f, 9.0f, 24.5f};
  pen.Fill(body, 4, theme::kInk);
  pen.Line(10.8f, 5.3f, 17.2f, 5.3f, 0.8f, theme::kGold);
  pen.Line(17.2f, 5.3f, 17.2f, 22.7f, 0.8f, theme::kGold);
  pen.Line(17.2f, 22.7f, 10.8f, 22.7f, 0.8f, theme::kGold);
  pen.Line(10.8f, 22.7f, 10.8f, 5.3f, 0.8f, theme::kGold);
  pen.Line(14.0f, 20.0f, 14.0f, 17.6f, 1.0f, theme::kGold);
  pen.Line(12.4f, 15.2f, 15.6f, 15.2f, 1.0f, theme::kGold);
  pen.Line(14.0f, 12.6f, 14.0f, 8.4f, 1.0f, theme::kGold);
}

// 休整：一盏油灯，灯碗上一朵火苗。
void DrawLamp(const Pen& pen) {
  const float base[] = {8.5f, 3.0f, 19.5f, 3.0f, 17.5f, 6.0f, 10.5f, 6.0f};
  pen.Fill(base, 4, theme::kInk);
  pen.Line(14.0f, 6.0f, 14.0f, 9.5f, 2.2f, theme::kInk);
  const float dish[] = {6.5f, 13.0f, 21.5f, 13.0f, 18.0f, 9.5f, 10.0f, 9.5f};
  pen.Fill(dish, 4, theme::kInk);
  const float flame[] = {14.0f, 25.5f, 17.6f, 18.0f, 14.0f, 13.8f, 10.4f, 18.0f};
  pen.Fill(flame, 4, kFlame);
  const float core[] = {14.0f, 21.5f, 15.6f, 17.6f, 14.0f, 15.2f, 12.4f, 17.6f};
  pen.Fill(core, 4, theme::kGold);
}

// 宝箱：一个装书的匣子，梯形的盖子，中间一枚描金的搭扣。
void DrawBookBox(const Pen& pen) {
  const float body[] = {4.0f, 4.5f, 24.0f, 4.5f, 24.0f, 14.5f, 4.0f, 14.5f};
  pen.Fill(body, 4, theme::kInk);
  const float lid[] = {4.0f, 15.6f, 24.0f, 15.6f, 22.0f, 21.5f, 6.0f, 21.5f};
  pen.Fill(lid, 4, theme::kInk);
  pen.Line(8.0f, 5.8f, 8.0f, 13.2f, 0.9f, theme::kPaper);
  pen.Line(20.0f, 5.8f, 20.0f, 13.2f, 0.9f, theme::kPaper);
  const float clasp[] = {12.3f, 11.5f, 15.7f, 11.5f, 15.7f, 16.9f, 12.3f, 16.9f};
  pen.Fill(clasp, 4, theme::kGold);
}

}  // namespace

cocos2d::Node* MakeMapIcon(NodeType type, float size, float strength) {
  auto* root = cocos2d::Node::create();
  if (type == NodeType::kBoss) {
    // 首领：一方朱红大印。
    cocos2d::Node* seal = MakeSeal("首", size, theme::kCinnabar);
    seal->setPosition(-size / 2, -size / 2);
    seal->setCascadeOpacityEnabled(true);
    seal->setOpacity(static_cast<uint8_t>(255.0f * strength));
    root->addChild(seal);
    return root;
  }
  auto* draw = cocos2d::DrawNode::create();
  const Pen pen(draw, size, strength);
  switch (type) {
    case NodeType::kBattle:
      DrawBrush(pen);
      break;
    case NodeType::kElite:
      DrawMask(pen);
      break;
    case NodeType::kEvent:
      DrawQuestion(pen);
      break;
    case NodeType::kShop:
      DrawInkStick(pen);
      break;
    case NodeType::kRest:
      DrawLamp(pen);
      break;
    case NodeType::kTreasure:
      DrawBookBox(pen);
      break;
    case NodeType::kBoss:
      break;
  }
  root->addChild(draw);
  return root;
}

}  // namespace deckbuilder
