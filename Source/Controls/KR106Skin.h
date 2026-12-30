#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <BinaryData.h>
#include <cmath>
#include <utility>
#include <vector>

// Habillage de KR-106 V2 : les deux facades (Juno-60 / Juno-106) et leurs pieces.
//
// Les images sont faites a 4x. Chacune est reduite UNE fois a la taille exacte de l'ecran,
// gardee en memoire, puis posee pixel pour pixel : c'est net et rapide a toutes les tailles.
// Ce fichier ne fait que dessiner ; il ne connait ni le son ni les reglages.
class KR106Skin
{
public:
  static constexpr float kArt = 4.f; // pixels d'image par pixel de base

  // Facade entiere, de w x h (unites de g), coin en 0,0.
  void paintFacade(juce::Graphics& g, float w, float h)
  {
    const float px = pixelScale(g);
    auto& scaled = j106 ? mFacade106 : mFacade60;
    if (j106)
      fit(scaled, BinaryData::facade106_png, BinaryData::facade106_pngSize, w * px, h * px);
    else
      fit(scaled, BinaryData::facade60_png, BinaryData::facade60_pngSize, w * px, h * px);
    place(g, scaled, px, 0, 0, {}, juce::roundToInt(w * px), juce::roundToInt(h * px));
  }

  // Pieces posees sur la facade. Leur ombre est deja dans l'image.
  enum Piece
  {
    kCurseur, kMolette,
    kBoutonCreme, kBoutonJaune, kBoutonOrange, kBoutonSarcelle,
    kBoutonCremeEnfonce, kBoutonJauneEnfonce, kBoutonOrangeEnfonce, kBoutonSarcelleEnfonce,
    kTemoinEteint, kTemoinAllume,
    kLevierV0, kLevierV1, kLevierV2, kLevierH0, kLevierH1, kLevierH2,
    kBoutonRond, kPower, kPowerEteint,
    kToucheBlanche, kToucheBlancheEnfoncee, kToucheNoire, kToucheNoireEnfoncee,
    kNumPieces
  };

  bool j106 = true;   // facade affichee
  bool draft = false; // vrai pendant qu'on etire la fenetre : images deja pretes, simplement etirees

  // Pose une piece, centre de l'image en (cx, cy) dans le controle c. La position est arrondie
  // au pixel d'ecran (et non au pixel de base), donc elle avance sans saut a toutes les tailles.
  void paint(juce::Graphics& g, const juce::Component& c, Piece piece, float cx, float cy)
  {
    const float px = pixelScale(g);
    auto& s = mPieces[piece];
    if (s.px != px && !(draft && s.image.isValid()))
    {
      const auto data = source(piece);
      const auto art = juce::ImageCache::getFromMemory(data.first, data.second);
      fit(s.image, data.first, data.second, art.getWidth() / kArt * px, art.getHeight() / kArt * px);
      s.px = px;
    }
    const int w = juce::roundToInt(s.image.getWidth() * px / s.px), h = juce::roundToInt(s.image.getHeight() * px / s.px);
    const auto origin = c.getPosition();
    place(g, s.image, px,
          juce::roundToInt((origin.x + cx) * px - w * 0.5f),
          juce::roundToInt((origin.y + cy) * px - h * 0.5f), origin, w, h);
  }

  // Les 36 touches blanches, coin en (0, y) dans le controle c. Reduites d'un seul bloc : reduites
  // une a une, leurs lignes de separation seraient inegales aux tailles comme 125 %.
  template <typename IsDown>
  void paintWhiteKeys(juce::Graphics& g, const juce::Component& c, int y, IsDown isDown)
  {
    const float px = pixelScale(g);
    for (int down = 0; down < 2; ++down)
    {
      auto& s = mWhiteKeys[down];
      if (s.px == px || (draft && s.image.isValid())) continue;
      const auto data = source(down ? kToucheBlancheEnfoncee : kToucheBlanche);
      const auto key = juce::ImageCache::getFromMemory(data.first, data.second);
      juce::Image row(juce::Image::RGB, key.getWidth() * 36, key.getHeight(), true, juce::SoftwareImageType());
      {
        juce::Graphics r(row);
        for (int i = 0; i < 36; ++i) r.drawImageAt(key, i * key.getWidth(), 0);
      }
      s.image = resample(row, juce::roundToInt(row.getWidth() / kArt * px), juce::roundToInt(row.getHeight() / kArt * px));
      s.px = px;
    }
    const auto origin = c.getPosition();
    const int x = juce::roundToInt(origin.x * px), top = juce::roundToInt((origin.y + y) * px);
    const int w = juce::roundToInt(mWhiteKeys[0].image.getWidth() * px / mWhiteKeys[0].px),
              h = juce::roundToInt(mWhiteKeys[0].image.getHeight() * px / mWhiteKeys[0].px);
    place(g, mWhiteKeys[0].image, px, x, top, origin, w, h);
    for (int i = 0; i < 36; ++i)
      if (isDown(i))
      {
        juce::Graphics::ScopedSaveState save(g);
        if (g.reduceClipRegion(i * 22, y, 22, 107)) place(g, mWhiteKeys[1].image, px, x, top, origin, w, h);
      }
  }

private:
  struct Scaled { juce::Image image; float px = 0.f; };
  juce::Image mFacade60, mFacade106;
  Scaled mPieces[kNumPieces], mWhiteKeys[2];

  static std::pair<const char*, int> source(Piece piece)
  {
    using namespace BinaryData;
    static const std::pair<const char*, int> all[] = {
      { curseurombre_png, curseurombre_pngSize }, { moletteombre_png, moletteombre_pngSize },
      { boutoncremeombre_png, boutoncremeombre_pngSize }, { boutonjauneombre_png, boutonjauneombre_pngSize },
      { boutonorangeombre_png, boutonorangeombre_pngSize }, { boutonsarcelleombre_png, boutonsarcelleombre_pngSize },
      { boutoncremeenfonceombre_png, boutoncremeenfonceombre_pngSize }, { boutonjauneenfonceombre_png, boutonjauneenfonceombre_pngSize },
      { boutonorangeenfonceombre_png, boutonorangeenfonceombre_pngSize }, { boutonsarcelleenfonceombre_png, boutonsarcelleenfonceombre_pngSize },
      { temoineteint_png, temoineteint_pngSize }, { temoinallumehalo_png, temoinallumehalo_pngSize },
      { levierv0ombre_png, levierv0ombre_pngSize }, { levierv1ombre_png, levierv1ombre_pngSize }, { levierv2ombre_png, levierv2ombre_pngSize },
      { levierh0ombre_png, levierh0ombre_pngSize }, { levierh1ombre_png, levierh1ombre_pngSize }, { levierh2ombre_png, levierh2ombre_pngSize },
      { boutonrondombre_png, boutonrondombre_pngSize }, { powerombre_png, powerombre_pngSize }, { powereteintombre_png, powereteintombre_pngSize },
      { toucheblanche_png, toucheblanche_pngSize }, { toucheblancheenfoncee_png, toucheblancheenfoncee_pngSize },
      { touchenoireombre_png, touchenoireombre_pngSize }, { touchenoireenfonceeombre_png, touchenoireenfonceeombre_pngSize } };
    static_assert(sizeof(all) / sizeof(all[0]) == kNumPieces, "une image par piece");
    return all[piece];
  }

  static float pixelScale(juce::Graphics& g) { return g.getInternalContext().getPhysicalPixelScaleFactor(); }

  void fit(juce::Image& scaled, const void* data, int size, float w, float h)
  {
    const int iw = juce::jmax(1, juce::roundToInt(w)), ih = juce::jmax(1, juce::roundToInt(h));
    if (draft && scaled.isValid()) return;
    if (scaled.getWidth() != iw || scaled.getHeight() != ih)
      scaled = resample(juce::ImageCache::getFromMemory(data, size), iw, ih);
  }

  static void place(juce::Graphics& g, const juce::Image& img, float px, int x, int y, juce::Point<int> origin, int w, int h)
  {
    juce::Graphics::ScopedSaveState save(g);
    g.addTransform(juce::AffineTransform::scale(static_cast<float>(w) / img.getWidth(), static_cast<float>(h) / img.getHeight())
                     .scaled(1.f / px)
                     .translated(x / px - origin.x, y / px - origin.y));
    g.setOpacity(1.f); // sinon l'image prend l'opacite de la derniere couleur
    g.drawImageAt(img, 0, 0);
  }

  // Pixels source et poids de chaque pixel d'arrivee, sur un axe (Lanczos a 3 lobes, elargi au
  // rapport de reduction : net, et sans crenelage quand on reduit).
  struct Axis { std::vector<int> first; std::vector<float> weight; int taps = 0; };

  static float sinc(float t)
  {
    const float a = juce::MathConstants<float>::pi * t;
    return a < 1.0e-4f ? 1.f : std::sin(a) / a;
  }

  static Axis makeAxis(int from, int to)
  {
    const float ratio = static_cast<float>(from) / to, width = juce::jmax(1.f, ratio);
    Axis a;
    a.taps = static_cast<int>(std::ceil(6.f * width)) + 1;
    a.first.resize(static_cast<size_t>(to));
    a.weight.resize(static_cast<size_t>(to * a.taps));
    for (int i = 0; i < to; ++i)
    {
      const float centre = (i + 0.5f) * ratio - 0.5f;
      const int first = static_cast<int>(std::ceil(centre - 3.f * width));
      a.first[static_cast<size_t>(i)] = first;
      float* w = &a.weight[static_cast<size_t>(i * a.taps)];
      float sum = 0.f;
      for (int k = 0; k < a.taps; ++k)
      {
        const float t = std::abs((first + k - centre) / width);
        w[k] = t < 3.f ? sinc(t) * sinc(t / 3.f) : 0.f;
        sum += w[k];
      }
      for (int k = 0; k < a.taps; ++k) w[k] /= sum;
    }
    return a;
  }

  static juce::Image resample(const juce::Image& source, int w, int h)
  {
    if (!source.isValid()) return {};
    const juce::Image src = source.convertedToFormat(juce::Image::ARGB);
    const int sw = src.getWidth(), sh = src.getHeight();
    const juce::Image::BitmapData in(src, juce::Image::BitmapData::readOnly);
    const Axis ax = makeAxis(sw, w), ay = makeAxis(sh, h);

    // Largeur d'abord, puis hauteur. Les couleurs sont deja multipliees par l'opacite.
    std::vector<float> mid(static_cast<size_t>(w) * sh * 4);
    for (int y = 0; y < sh; ++y)
    {
      const juce::uint8* line = in.getLinePointer(y);
      float* out = &mid[static_cast<size_t>(y) * w * 4];
      for (int x = 0; x < w; ++x, out += 4)
      {
        const float* wt = &ax.weight[static_cast<size_t>(x * ax.taps)];
        float c[4] = {};
        for (int k = 0; k < ax.taps; ++k)
        {
          const juce::uint8* p = line + juce::jlimit(0, sw - 1, ax.first[static_cast<size_t>(x)] + k) * in.pixelStride;
          for (int j = 0; j < 4; ++j) c[j] += wt[k] * p[j];
        }
        for (int j = 0; j < 4; ++j) out[j] = c[j];
      }
    }

    juce::Image dst(source.hasAlphaChannel() ? juce::Image::ARGB : juce::Image::RGB, w, h, false);
    juce::Image::BitmapData to(dst, juce::Image::BitmapData::writeOnly);
    std::vector<float> row(static_cast<size_t>(w) * 4);
    for (int y = 0; y < h; ++y)
    {
      std::fill(row.begin(), row.end(), 0.f);
      for (int k = 0; k < ay.taps; ++k)
      {
        const float wt = ay.weight[static_cast<size_t>(y * ay.taps + k)];
        const float* m = &mid[static_cast<size_t>(juce::jlimit(0, sh - 1, ay.first[static_cast<size_t>(y)] + k)) * w * 4];
        for (size_t i = 0; i < row.size(); ++i) row[i] += wt * m[i];
      }
      juce::uint8* line = to.getLinePointer(y);
      for (int x = 0; x < w; ++x, line += to.pixelStride)
      {
        const float* c = &row[static_cast<size_t>(x) * 4];
        const float alpha = juce::jlimit(0.f, 255.f, c[juce::PixelARGB::indexA]);
        auto channel = [&](int i) { return static_cast<juce::uint8>(juce::jlimit(0.f, alpha, c[i]) + 0.5f); };
        const juce::PixelARGB p(static_cast<juce::uint8>(alpha + 0.5f), channel(juce::PixelARGB::indexR),
                                channel(juce::PixelARGB::indexG), channel(juce::PixelARGB::indexB));
        if (dst.isARGB()) reinterpret_cast<juce::PixelARGB*>(line)->set(p);
        else              reinterpret_cast<juce::PixelRGB*>(line)->set(p);
      }
    }
    return dst;
  }
};

// Controle dessine avec les pieces de l'habillage. Il ne garde que la souris : c'est la couche
// KR106SkinLayer, son parent, qui le dessine. L'ombre et le halo depassent sa zone cliquable ;
// les dessiner dans le parent evite qu'un voisin ou une infobulle en efface un bout.
class KR106SkinnedControl : public juce::Component
{
public:
  static constexpr int kOverflow = 6; // de combien le dessin peut depasser la zone cliquable

  explicit KR106SkinnedControl(KR106Skin& skin) : mSkin(skin) {}

  virtual void paintSkin(juce::Graphics&) = 0; // coin de la zone cliquable en 0,0
  juce::Rectangle<int> getSkinBounds() const { return getBounds().expanded(kOverflow); }

  void paint(juce::Graphics&) final {}
  void repaint() { if (auto* parent = getParentComponent()) parent->repaint(getSkinBounds()); }

protected:
  KR106Skin& mSkin;
};

// Couche qui porte tous les controles et dessine ceux de l'habillage, dans leur ordre d'ajout.
class KR106SkinLayer : public juce::Component
{
public:
  void paint(juce::Graphics& g) override
  {
    const auto clip = g.getClipBounds();
    for (auto* child : getChildren())
      if (auto* ctrl = dynamic_cast<KR106SkinnedControl*>(child))
        if (ctrl->isVisible() && clip.intersects(ctrl->getSkinBounds()))
        {
          juce::Graphics::ScopedSaveState save(g);
          g.setOrigin(ctrl->getPosition());
          ctrl->paintSkin(g);
        }
  }
};
