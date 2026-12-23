#include "HardwareStyle.h"
#include <cmath>

namespace yowell::ui::hw
{

namespace
{
constexpr float kPiF = 3.14159265358979323846f;

// 512 x 256 tiles generated once: anodized black (fine grain) and brushed aluminium (long streaks)
juce::Image makeTile(Plate plate)
{
    const bool silver = plate == Plate::Silver;
    constexpr int W = 512, H = 256;
    juce::Image img(juce::Image::RGB, W, H, false, juce::SoftwareImageType());
    juce::Random rnd(silver ? 0x5a1fe2 : 0x1b2c3d);
    juce::Image::BitmapData bd(img, juce::Image::BitmapData::writeOnly);
    const float base = silver ? 184.0f : 29.0f;
    for (int y = 0; y < H; ++y)
    {
        const float row = (rnd.nextFloat() - 0.5f) * (silver ? 11.0f : 3.0f);
        float streak = 0.0f;
        for (int x = 0; x < W; ++x)
        {
            streak = streak * (silver ? 0.965f : 0.6f) + (rnd.nextFloat() - 0.5f) * (silver ? 3.2f : 2.0f);
            const float noise = (rnd.nextFloat() - 0.5f) * (silver ? 3.0f : 5.5f);
            const float v = juce::jlimit(0.0f, 255.0f, base + row + streak + noise);
            const auto c = static_cast<juce::uint8>(v);
            const auto b = static_cast<juce::uint8>(juce::jlimit(0.0f, 255.0f, v + (silver ? -2.0f : 2.0f)));
            bd.setPixelColour(x, y, juce::Colour(c, c, b));
        }
    }
    return img;
}

const juce::Image& tile(Plate plate)
{
    static const juce::Image black = makeTile(Plate::Black);
    static const juce::Image silver = makeTile(Plate::Silver);
    return plate == Plate::Silver ? silver : black;
}

juce::Point<float> polar(juce::Point<float> c, float r, float angle)
{
    return { c.x + r * std::sin(angle), c.y - r * std::cos(angle) };
}
} // namespace

juce::String upper(const juce::String& s)
{
    juce::String out;
    out.preallocateBytes(s.getNumBytesAsUTF8() + 8);
    for (auto p = s.getCharPointer(); !p.isEmpty();)
    {
        juce::juce_wchar c = p.getAndAdvance();
        if ((c >= 0xE0 && c <= 0xFE && c != 0xF7) || (c >= 'a' && c <= 'z'))
            c -= 0x20;                         // Latin-1 letters: a-z and à..þ
        else if (c == 0x153) c = 0x152;        // œ
        else if (c == 0x253) c = 0x181;        // ɓ -> Ɓ (Pulaar)
        else if (c == 0x257) c = 0x18A;        // ɗ -> Ɗ
        else if (c == 0x14B) c = 0x14A;        // ŋ -> Ŋ
        else if (c == 0x1B4) c = 0x1B3;        // ƴ -> Ƴ
        else if (c == 0x272) c = 0x19D;        // ɲ -> Ɲ
        else
            c = juce::CharacterFunctions::toUpperCase(c);
        out += juce::String::charToString(c);
    }
    return out;
}

void drawScrew(juce::Graphics& g, juce::Point<float> c, float r, float angle)
{
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillEllipse(c.x - r - 1.0f, c.y - r - 0.5f, (r + 1.0f) * 2.0f, (r + 1.0f) * 2.0f);
    juce::ColourGradient head(juce::Colour(0xffd9d9d6), c.x - r * 0.6f, c.y - r * 0.6f,
                              juce::Colour(0xff5c5c5e), c.x + r * 0.7f, c.y + r * 0.8f, false);
    g.setGradientFill(head);
    g.fillEllipse(c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    g.setColour(juce::Colour(0xff2a2a2c));
    for (int k = 0; k < 2; ++k)
    {
        const float a = angle + static_cast<float>(k) * kPiF * 0.5f;
        g.drawLine(juce::Line<float>(polar(c, r * 0.72f, a), polar(c, r * 0.72f, a + kPiF)), r * 0.34f);
    }
    g.setColour(juce::Colours::white.withAlpha(0.35f));
    g.drawEllipse(c.x - r + 0.5f, c.y - r + 0.5f, r * 2.0f - 1.0f, r * 2.0f - 1.0f, 0.6f);
}

void drawPlate(juce::Graphics& g, juce::Rectangle<float> r, Plate plate, bool screws, float corner)
{
    const bool silver = plate == Plate::Silver;
    // drop shadow on the rack
    g.setColour(juce::Colours::black.withAlpha(0.6f));
    g.fillRoundedRectangle(r.translated(0.0f, 2.0f).expanded(1.0f), corner + 1.0f);

    g.setTiledImageFill(tile(plate), static_cast<int>(r.getX()), static_cast<int>(r.getY()), 1.0f);
    g.fillRoundedRectangle(r, corner);

    // light from above
    juce::ColourGradient shade(juce::Colours::white.withAlpha(silver ? 0.20f : 0.05f), 0.0f, r.getY(),
                               juce::Colours::black.withAlpha(silver ? 0.22f : 0.30f), 0.0f, r.getBottom(), false);
    g.setGradientFill(shade);
    g.fillRoundedRectangle(r, corner);

    // bevel
    g.setColour(juce::Colours::white.withAlpha(silver ? 0.55f : 0.14f));
    g.drawLine(r.getX() + corner, r.getY() + 0.8f, r.getRight() - corner, r.getY() + 0.8f, 1.0f);
    g.setColour(juce::Colours::black.withAlpha(silver ? 0.45f : 0.7f));
    g.drawLine(r.getX() + corner, r.getBottom() - 0.8f, r.getRight() - corner, r.getBottom() - 0.8f, 1.2f);
    g.setColour(juce::Colours::black.withAlpha(0.85f));
    g.drawRoundedRectangle(r.reduced(0.4f), corner, 1.0f);

    if (screws && r.getWidth() > 60.0f && r.getHeight() > 40.0f)
    {
        const float s = 4.2f, in = 8.5f;
        drawScrew(g, { r.getX() + in, r.getY() + in }, s, 0.4f);
        drawScrew(g, { r.getRight() - in, r.getY() + in }, s, 1.1f);
        drawScrew(g, { r.getX() + in, r.getBottom() - in }, s, 0.9f);
        drawScrew(g, { r.getRight() - in, r.getBottom() - in }, s, 0.2f);
    }
}

void drawKnob(juce::Graphics& g, juce::Rectangle<float> area, float pos, float start, float end,
              bool bipolar, float zeroPos, bool enabled, bool silverPlate)
{
    // the raised machined knob shared by all Diagnostic Music (Khus) plugins (CELLAL, MBAAWKA, KoraVox)
    const auto sq = area.withSizeKeepingCentre(juce::jmin(area.getWidth(), area.getHeight()),
                                               juce::jmin(area.getWidth(), area.getHeight()));
    const float r = sq.getWidth() * 0.5f - 1.0f;
    if (r < 6.0f)
        return;
    const auto c = sq.getCentre();
    const juce::Colour acc = silverPlate ? col::kAmberDeep : col::kAmber;

    // value ring: dark track, amber arc (from the centre when the range is bipolar)
    const float ringR = r * 0.90f, ringW = juce::jmax(2.0f, r * 0.12f);
    juce::Path track;
    track.addCentredArc(c.x, c.y, ringR, ringR, 0.0f, start, end, true);
    g.setColour(silverPlate ? juce::Colour(0xff9a968c) : juce::Colour(0xff3a3a37));
    g.strokePath(track, juce::PathStrokeType(ringW, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    const float from = start + (end - start) * (bipolar ? zeroPos : 0.0f);
    const float to = start + pos * (end - start);
    if (std::abs(to - from) > 0.001f)
    {
        juce::Path val;
        val.addCentredArc(c.x, c.y, ringR, ringR, 0.0f, juce::jmin(from, to), juce::jmax(from, to), true);
        const auto colr = enabled ? acc : acc.withSaturation(0.1f).withAlpha(0.4f);
        g.setColour(colr.withAlpha(0.25f));
        g.strokePath(val, juce::PathStrokeType(ringW + 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        g.setColour(colr);
        g.strokePath(val, juce::PathStrokeType(ringW, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    }
    // scale dots
    g.setColour((silverPlate ? col::kInk : juce::Colour(0xffb7a88b)).withAlpha(enabled ? 0.45f : 0.2f));
    const int ticks = r > 20.0f ? 10 : 6;
    for (int i = 0; i <= ticks; ++i)
    {
        const float a = start + (end - start) * static_cast<float>(i) / static_cast<float>(ticks);
        const auto pt = polar(c, r * 0.80f, a);
        g.fillEllipse(pt.x - 0.8f, pt.y - 0.8f, 1.6f, 1.6f);
    }

    // raised knob: cast shadow, knurled side wall, machined top face
    const float rb = r * 0.70f;
    const float lift = rb * 0.10f;
    for (int i = 0; i < 4; ++i)
    {
        const float e = rb * (1.0f + 0.05f * static_cast<float>(i));
        g.setColour(juce::Colours::black.withAlpha(0.16f - 0.03f * static_cast<float>(i)));
        g.fillEllipse(c.x - e + rb * 0.10f, c.y - e + rb * 0.20f + static_cast<float>(i), e * 2.0f, e * 2.0f);
    }
    const juce::Point<float> wc(c.x, c.y + lift * 0.5f);
    juce::ColourGradient wall(juce::Colour(0xff55534f), wc.x, wc.y - rb, juce::Colour(0xff101112), wc.x, wc.y + rb, false);
    wall.addColour(0.55, juce::Colour(0xff26272a));
    g.setGradientFill(wall);
    g.fillEllipse(wc.x - rb, wc.y - rb, rb * 2.0f, rb * 2.0f);
    {
        const int teeth = r > 20.0f ? 48 : 32;
        for (int i = 0; i < teeth; ++i)
        {
            const float a = 2.0f * kPiF * static_cast<float>(i) / static_cast<float>(teeth);
            const auto p1 = polar(wc, rb * 0.88f, a), p2 = polar(wc, rb * 0.995f, a);
            const float light = 0.5f + 0.5f * std::cos(a + 0.9f);
            g.setColour(juce::Colours::black.withAlpha(0.45f));
            g.drawLine({ p1, p2 }, 1.0f);
            g.setColour(juce::Colours::white.withAlpha(0.05f + 0.12f * light));
            g.drawLine({ p1.translated(0.6f, 0.0f), p2.translated(0.6f, 0.0f) }, 0.6f);
        }
    }
    g.setColour(juce::Colour(0xff0a0b0c));
    g.drawEllipse(wc.x - rb, wc.y - rb, rb * 2.0f, rb * 2.0f, 1.0f);
    const juce::Point<float> tc(c.x, c.y - lift * 0.6f);
    const float rt = rb * 0.84f;
    juce::ColourGradient top(juce::Colour(0xff77746d), tc.x - rt * 0.40f, tc.y - rt * 0.55f, juce::Colour(0xff17181a), tc.x + rt * 0.8f, tc.y + rt * 1.0f, true);
    top.addColour(0.30, juce::Colour(0xff464541));
    top.addColour(0.70, juce::Colour(0xff26282a));
    g.setGradientFill(top);
    g.fillEllipse(tc.x - rt, tc.y - rt, rt * 2.0f, rt * 2.0f);
    for (int k = 1; k <= 6; ++k)
    {
        const float rr = rt * static_cast<float>(k) / 7.0f;
        g.setColour(juce::Colours::white.withAlpha(k % 2 ? 0.030f : 0.018f));
        g.drawEllipse(tc.x - rr, tc.y - rr, rr * 2.0f, rr * 2.0f, 0.7f);
    }
    juce::ColourGradient rim(juce::Colours::white.withAlpha(0.42f), tc.x, tc.y - rt, juce::Colours::black.withAlpha(0.6f), tc.x, tc.y + rt, false);
    g.setGradientFill(rim);
    g.drawEllipse(tc.x - rt, tc.y - rt, rt * 2.0f, rt * 2.0f, juce::jmax(1.0f, r * 0.035f));
    juce::ColourGradient spec(juce::Colours::white.withAlpha(0.20f), tc.x - rt * 0.25f, tc.y - rt * 0.55f,
                              juce::Colours::white.withAlpha(0.0f), tc.x - rt * 0.25f, tc.y + rt * 0.05f, false);
    g.setGradientFill(spec);
    g.fillEllipse(tc.x - rt * 0.72f, tc.y - rt * 0.88f, rt * 1.2f, rt * 0.72f);

    // pointer: cream line with its shadow, and an amber dot at its tip
    const float ang = start + pos * (end - start);
    const auto p1 = polar(tc, rt * 0.30f, ang), p2 = polar(tc, rt * 0.90f, ang);
    const float pw = juce::jmax(2.0f, r * 0.075f);
    g.setColour(juce::Colours::black.withAlpha(0.65f));
    g.drawLine({ p1.translated(0.7f, 1.0f), p2.translated(0.7f, 1.0f) }, pw + 0.8f);
    g.setColour(enabled ? col::kCream : juce::Colour(0xff8c877c));
    g.drawLine({ p1, p2 }, pw);
    if (enabled)
    {
        g.setColour(acc.withAlpha(0.9f));
        g.fillEllipse(p2.x - pw * 0.55f, p2.y - pw * 0.55f, pw * 1.1f, pw * 1.1f);
    }
    else
    {
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillEllipse(c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    }
}

void drawLitButton(juce::Graphics& g, juce::Rectangle<float> r, bool on, bool hover, bool down)
{
    if (on)
    {
        g.setColour(col::kAmber.withAlpha(0.22f));
        g.fillRoundedRectangle(r.expanded(2.5f), 5.0f);
    }
    juce::ColourGradient bezel(juce::Colour(0xff36363a), 0.0f, r.getY(), juce::Colour(0xff09090a), 0.0f, r.getBottom(), false);
    g.setGradientFill(bezel);
    g.fillRoundedRectangle(r, 3.5f);
    g.setColour(juce::Colours::black);
    g.drawRoundedRectangle(r.reduced(0.4f), 3.5f, 1.0f);

    const auto face = r.reduced(2.5f);
    if (on)
    {
        juce::ColourGradient lit(juce::Colour(0xffffe49a), 0.0f, face.getY(),
                                 down ? col::kAmberDeep.darker(0.2f) : col::kAmberDeep, 0.0f, face.getBottom(), false);
        g.setGradientFill(lit);
        g.fillRoundedRectangle(face, 2.0f);
        g.setColour(juce::Colours::white.withAlpha(0.55f));
        g.drawLine(face.getX() + 2.0f, face.getY() + 1.0f, face.getRight() - 2.0f, face.getY() + 1.0f, 1.0f);
    }
    else
    {
        const auto top = juce::Colour(0xff444448).brighter(hover ? 0.18f : 0.0f);
        juce::ColourGradient off(down ? top.darker(0.4f) : top, 0.0f, face.getY(),
                                 juce::Colour(0xff1d1d20), 0.0f, face.getBottom(), false);
        g.setGradientFill(off);
        g.fillRoundedRectangle(face, 2.0f);
        g.setColour(juce::Colours::white.withAlpha(0.10f));
        g.drawLine(face.getX() + 2.0f, face.getY() + 0.8f, face.getRight() - 2.0f, face.getY() + 0.8f, 0.8f);
    }
}

void drawDisplayWindow(juce::Graphics& g, juce::Rectangle<float> r, bool focused)
{
    juce::ColourGradient bezel(juce::Colour(0xff0a0a0b), 0.0f, r.getY(), juce::Colour(0xff3a3a3d), 0.0f, r.getBottom(), false);
    g.setGradientFill(bezel);
    g.fillRoundedRectangle(r, 3.0f);
    const auto w = r.reduced(2.0f);
    juce::ColourGradient glass(juce::Colour(0xff1d1407), 0.0f, w.getY(), juce::Colour(0xff0d0904), 0.0f, w.getBottom(), false);
    g.setGradientFill(glass);
    g.fillRoundedRectangle(w, 2.0f);
    g.setColour(juce::Colours::black.withAlpha(0.7f));
    g.drawLine(w.getX() + 1.0f, w.getY() + 1.0f, w.getRight() - 1.0f, w.getY() + 1.0f, 1.5f);
    g.setColour((focused ? col::kAmber : col::kAmber.withAlpha(0.25f)));
    g.drawRoundedRectangle(w, 2.0f, focused ? 1.0f : 0.6f);
}

void drawScreen(juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour(juce::Colours::black.withAlpha(0.6f));
    g.fillRoundedRectangle(r.translated(0.0f, 2.0f), 7.0f);
    juce::ColourGradient bezel(juce::Colour(0xff3a3a3e), 0.0f, r.getY(), juce::Colour(0xff0b0b0c), 0.0f, r.getBottom(), false);
    g.setGradientFill(bezel);
    g.fillRoundedRectangle(r, 7.0f);
    g.setColour(juce::Colours::white.withAlpha(0.12f));
    g.drawLine(r.getX() + 7.0f, r.getY() + 0.8f, r.getRight() - 7.0f, r.getY() + 0.8f, 1.0f);

    const auto s = r.reduced(5.0f);
    juce::ColourGradient glass(col::kScreenTop, 0.0f, s.getY(), col::kScreenBot, 0.0f, s.getBottom(), false);
    g.setGradientFill(glass);
    g.fillRoundedRectangle(s, 4.0f);
    // reflection
    juce::ColourGradient refl(juce::Colours::white.withAlpha(0.06f), s.getX(), s.getY(),
                              juce::Colours::white.withAlpha(0.0f), s.getX() + s.getWidth() * 0.45f, s.getBottom(), false);
    g.setGradientFill(refl);
    g.fillRoundedRectangle(s, 4.0f);
    g.setColour(juce::Colours::black.withAlpha(0.8f));
    g.drawRoundedRectangle(s, 4.0f, 1.2f);
}

void drawEngravedTitle(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, Plate plate, bool rtl)
{
    const bool silver = plate == Plate::Silver;
    auto font = juce::Font(juce::FontOptions(13.0f, juce::Font::bold));
    font.setExtraKerningFactor(0.12f);
    const auto up = upper(text);
    float tw = juce::GlyphArrangement::getStringWidth(font, up);
    const float room = r.getWidth() - (silver ? 22.0f : 4.0f);
    if (tw > room && tw > 0.0f)
    {
        // long titles (some languages) shrink to fit instead of being cut
        font = font.withHeight(juce::jmax(8.5f, 13.0f * room / tw));
        tw = juce::GlyphArrangement::getStringWidth(font, up);
    }
    g.setFont(font);
    const auto just = rtl ? juce::Justification::centredRight : juce::Justification::centredLeft;

    g.setColour(silver ? juce::Colours::white.withAlpha(0.55f) : juce::Colours::black.withAlpha(0.9f));
    g.drawText(up, r.translated(0.0f, 1.0f), just, true);
    g.setColour(silver ? col::kInk : col::kGold);
    g.drawText(up, r, just, true);

    const float y = r.getCentreY() + 0.5f;
    g.setColour((silver ? col::kInk : col::kGold).withAlpha(0.35f));
    if (!rtl)
        g.drawLine(r.getX() + tw + 10.0f, y, r.getRight(), y, 1.0f);
    else
        g.drawLine(r.getX(), y, r.getRight() - tw - 10.0f, y, 1.0f);
    if (silver)
    {
        // pilot lamp, like the red jewel lights of tube gear
        const float lx = rtl ? r.getX() + 4.0f : r.getRight() - 4.0f;
        g.setColour(col::kLampRed.withAlpha(0.35f));
        g.fillEllipse(lx - 7.0f, y - 7.0f, 14.0f, 14.0f);
        juce::ColourGradient lamp(juce::Colour(0xffffb3a0), lx - 2.0f, y - 3.0f, col::kLampRed.darker(0.4f), lx + 3.0f, y + 4.0f, true);
        g.setGradientFill(lamp);
        g.fillEllipse(lx - 4.5f, y - 4.5f, 9.0f, 9.0f);
    }
}

// ------------------------------------------------------------------ VU meter
VuMeter::VuMeter(juce::String caption) : caption_(std::move(caption))
{
    setInterceptsMouseClicks(false, false);
}

void VuMeter::pushLevelDb(float peakDb, float dt)
{
    const float target = juce::jlimit(-22.0f, 4.0f, peakDb + 15.0f);
    const float a = 1.0f - std::exp(-juce::jmax(dt, 0.001f) / 0.3f); // classic 300 ms ballistics
    const float before = vu_;
    vu_ += (target - vu_) * a;
    peakHold_ = target > peakHold_ ? target : peakHold_ - dt * 6.0f;
    if (std::abs(before - vu_) > 0.01f || peakHold_ > 0.5f)
        repaint();
}

juce::Image VuMeter::renderLayer(int layer, float scale)
{
    juce::Image img(juce::Image::ARGB, juce::jmax(1, juce::roundToInt(static_cast<float>(getWidth()) * scale)),
                    juce::jmax(1, juce::roundToInt(static_cast<float>(getHeight()) * scale)), true);
    juce::Graphics ig(img);
    ig.addTransform(juce::AffineTransform::scale(scale));
    paintLayer(ig, layer);
    return img;
}

void VuMeter::paint(juce::Graphics& g)
{
    const float scale = juce::jlimit(1.0f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (!under_.isValid() || cachedFor_ != getLocalBounds() || std::abs(cachedScale_ - scale) > 0.01f)
    {
        under_ = renderLayer(0, scale);
        over_ = renderLayer(2, scale);
        cachedFor_ = getLocalBounds();
        cachedScale_ = scale;
    }
    const auto toLocal = juce::AffineTransform::scale(1.0f / scale);
    g.drawImageTransformed(under_, toLocal);
    paintLayer(g, 1);
    g.drawImageTransformed(over_, toLocal);
}

void VuMeter::paintLayer(juce::Graphics& g, int layer)
{
    auto b = getLocalBounds().toFloat();
    const auto captionArea = b.removeFromBottom(18.0f);
    const auto face = b.reduced(5.0f);

    const juce::Point<float> pivot(face.getCentreX(), face.getBottom() + face.getHeight() * 0.32f);
    const float rr = face.getHeight() * 0.98f;
    const float span = std::asin(juce::jlimit(0.3f, 0.95f, (face.getWidth() * 0.5f - 16.0f) / (rr + 7.0f)));
    auto vuToAngle = [&](float vu)
    {
        const float lo = std::pow(10.0f, -20.0f / 20.0f), hi = std::pow(10.0f, 3.0f / 20.0f);
        const float p = (std::pow(10.0f, juce::jlimit(-22.0f, 4.0f, vu) / 20.0f) - lo) / (hi - lo);
        return -span + 2.0f * span * p;
    };

    if (layer == 0)
    {
        // chrome bezel
        juce::ColourGradient chrome(juce::Colour(0xffa9a9a7), 0.0f, b.getY(), juce::Colour(0xff2d2d2f), 0.0f, b.getBottom(), false);
        g.setGradientFill(chrome);
        g.fillRoundedRectangle(b, 6.0f);
        g.setColour(juce::Colours::black);
        g.fillRoundedRectangle(b.reduced(3.0f), 4.0f);

        // back-lit face
        juce::ColourGradient light(juce::Colour(0xfffff2c9), face.getCentreX(), face.getY() + face.getHeight() * 0.7f,
                                   juce::Colour(0xffd99a47), face.getX(), face.getY(), true);
        g.setGradientFill(light);
        g.fillRoundedRectangle(face, 3.0f);

        g.saveState();
        g.reduceClipRegion(face.toNearestInt());
        juce::Path arc;
        arc.addCentredArc(pivot.x, pivot.y, rr, rr, 0.0f, vuToAngle(-20.0f), vuToAngle(0.0f), true);
        g.setColour(juce::Colour(0xff1a1208));
        g.strokePath(arc, juce::PathStrokeType(1.3f));
        juce::Path red;
        red.addCentredArc(pivot.x, pivot.y, rr - 2.0f, rr - 2.0f, 0.0f, vuToAngle(0.0f), vuToAngle(3.0f), true);
        g.setColour(juce::Colour(0xffc0281b));
        g.strokePath(red, juce::PathStrokeType(4.0f));

        const float marks[] = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };
        g.setFont(juce::Font(juce::FontOptions(juce::jlimit(7.5f, 11.0f, face.getHeight() * 0.10f), juce::Font::bold)));
        for (float m : marks)
        {
            const float a = vuToAngle(m);
            g.setColour(m > 0.0f ? juce::Colour(0xffb0200f) : juce::Colour(0xff1a1208));
            g.drawLine(juce::Line<float>(polar(pivot, rr, a), polar(pivot, rr + 7.0f, a)), 1.3f);
            const auto tp = polar(pivot, rr - 12.0f, a);
            const juce::String txt = juce::String(static_cast<int>(std::abs(m)));
            g.drawText(txt, juce::Rectangle<float>(tp.x - 12.0f, tp.y - 6.0f, 24.0f, 12.0f), juce::Justification::centred);
        }
        g.setColour(juce::Colour(0xff1a1208));
        g.setFont(juce::Font(juce::FontOptions(juce::jlimit(10.0f, 17.0f, face.getHeight() * 0.16f), juce::Font::bold)));
        g.drawText("VU", juce::Rectangle<float>(face.getCentreX() - 30.0f, face.getY() + face.getHeight() * 0.50f, 60.0f, 18.0f),
                   juce::Justification::centred);
        g.restoreState();

        g.setColour(col::kGold);
        auto font = juce::Font(juce::FontOptions(10.0f, juce::Font::bold));
        font.setExtraKerningFactor(0.1f);
        g.setFont(font);
        g.drawFittedText(upper(caption_), captionArea.toNearestInt(), juce::Justification::centred, 1, 0.6f);
        return;
    }

    g.saveState();
    g.reduceClipRegion(face.toNearestInt());
    if (layer == 1)
    {
        // needle (+ shadow)
        const float na = vuToAngle(vu_);
        g.setColour(juce::Colours::black.withAlpha(0.22f));
        g.drawLine(juce::Line<float>(pivot.translated(3.0f, 2.0f), polar(pivot, rr + 6.0f, na).translated(3.0f, 2.0f)), 1.6f);
        g.setColour(juce::Colour(0xff111111));
        g.drawLine(juce::Line<float>(pivot, polar(pivot, rr + 6.0f, na)), 1.5f);

        // peak lamp
        const bool peak = peakHold_ > 0.8f;
        const float lr = 3.5f;
        const juce::Point<float> lp(face.getRight() - 9.0f, face.getY() + 9.0f);
        if (peak)
        {
            g.setColour(col::kLampRed.withAlpha(0.4f));
            g.fillEllipse(lp.x - lr * 2.0f, lp.y - lr * 2.0f, lr * 4.0f, lr * 4.0f);
        }
        g.setColour(peak ? juce::Colour(0xffff5a3c) : juce::Colour(0xff5a1a12));
        g.fillEllipse(lp.x - lr, lp.y - lr, lr * 2.0f, lr * 2.0f);
    }
    else
    {
        // needle hood
        const float hoodH = face.getHeight() * 0.20f;
        juce::ColourGradient hood(juce::Colour(0xff3b3b3d), 0.0f, face.getBottom() - hoodH, juce::Colour(0xff080809), 0.0f, face.getBottom(), false);
        g.setGradientFill(hood);
        g.fillEllipse(face.getCentreX() - face.getWidth() * 0.34f, face.getBottom() - hoodH, face.getWidth() * 0.68f, hoodH * 2.0f);

        // glass
        juce::ColourGradient glass(juce::Colours::white.withAlpha(0.28f), 0.0f, face.getY(),
                                   juce::Colours::white.withAlpha(0.0f), 0.0f, face.getCentreY(), false);
        g.setGradientFill(glass);
        g.fillRect(face.withHeight(face.getHeight() * 0.5f));
    }
    g.restoreState();
}

} // namespace yowell::ui::hw
