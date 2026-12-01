// LED Border — animated glowing window borders for KWin 6.8 (Wayland)
#pragma once

#include <effect/effect.h>
#include <effect/effectwindow.h>

#include <QColor>
#include <QElapsedTimer>
#include <QHash>
#include <memory>

namespace KWin
{
class GLShader;

class LedBorderEffect : public Effect
{
    Q_OBJECT

public:
    LedBorderEffect();
    ~LedBorderEffect() override;

    void reconfigure(ReconfigureFlags flags) override;
    void prePaintScreen(ScreenPrePaintData &data) override;
    void postPaintScreen() override;
    [[nodiscard]] bool paintWindow(const RenderTarget &renderTarget, const RenderViewport &viewport, EffectWindow *w, int mask, const Region &deviceRegion, WindowPaintData &data) override;
    bool isActive() const override { return true; }
    int requestedEffectChainPosition() const override { return 99; }

private:
    bool wants(EffectWindow *w) const;
    RectF outerRect(EffectWindow *w) const;
    void repaintWindow(EffectWindow *w);
    void repaintRing(EffectWindow *w);
    void ensureShader();

    std::unique_ptr<GLShader> m_shader;
    bool m_shaderFailed = false;
    QElapsedTimer m_clock;

    // fade in/out per window (0 = inactive look, 1 = active glow)
    QHash<EffectWindow *, qreal> m_activeLevel;
    qint64 m_lastFrameMs = 0;

    // config
    qreal m_borderWidth = 3.0;
    qreal m_glowSize = 18.0;
    qreal m_radius = 14.0;
    qreal m_hueSpeed = 0.08; // rainbow rotations per second
    qreal m_chaseSpeed = 0.35; // comet laps per second
    qreal m_glowStrength = 0.75;
    int m_ledCount = 0; // 0 = smooth, >0 = discrete LED dots
    bool m_rainbow = true;
    QColor m_color1 = QColor(0, 200, 255);
    QColor m_color2 = QColor(190, 60, 255);
    QColor m_inactiveColor = QColor(110, 120, 140);
    qreal m_inactiveWidth = 1.0;
    qreal m_inactiveOpacity = 0.55;
    bool m_maximized = true;
    qreal m_brightness = 0.7;
    qreal m_inactiveGlow = 0.22;
};

} // namespace KWin
