// LED Border — animated glowing window borders for KWin 6.8 (Wayland)
#include "ledborder.h"

#include <core/rendertarget.h>
#include <core/renderviewport.h>
#include <effect/effecthandler.h>
#include <opengl/glshader.h>
#include <opengl/glshadermanager.h>
#include <opengl/glutils.h>
#include <opengl/glvertexbuffer.h>

#include <KConfigGroup>
#include <KSharedConfig>

#include <QVector2D>
#include <cmath>

namespace KWin
{

static const char s_vertex[] = R"(#version 140
uniform mat4 modelViewProjectionMatrix;
in vec2 position;
out vec2 pos;
void main(void)
{
    pos = position;
    gl_Position = modelViewProjectionMatrix * vec4(position, 0.0, 1.0);
}
)";

static const char s_fragment[] = R"(#version 140
uniform vec4 rectPx;       // x, y, w, h (device px)
uniform float radius;
uniform float borderW;
uniform float glow;
uniform float time;
uniform float activeLvl;   // 0..1
uniform float opacity;
uniform float hueSpeed;
uniform float chaseSpeed;
uniform float glowStrength;
uniform float ledCount;
uniform float rainbow;
uniform vec3 color1;
uniform vec3 color2;
uniform vec3 inactiveColor;
uniform float inactiveW;
uniform float inactiveOpacity;
uniform float inactiveGlow;
uniform float brightness;

in vec2 pos;
out vec4 fragColor;

const float TAU = 6.28318530718;

float sdRoundBox(vec2 p, vec2 b, float r)
{
    vec2 q = abs(p) - b + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}

vec3 hsv2rgb(vec3 c)
{
    vec3 p = abs(fract(c.xxx + vec3(1.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0);
    return c.z * mix(vec3(1.0), clamp(p - 1.0, 0.0, 1.0), c.y);
}

void main(void)
{
    vec2 halfSize = rectPx.zw * 0.5;
    vec2 p = pos - (rectPx.xy + halfSize);
    float r = min(radius, min(halfSize.x, halfSize.y));
    float d = sdRoundBox(p, halfSize, r);

    if (d < -max(borderW, inactiveW) - 2.0) {
        discard;
    }

    // position around the perimeter, 0..1, clockwise from the left
    vec2 pn = p / max(halfSize, vec2(1.0));
    float ang = atan(pn.y, pn.x) / TAU + 0.5;

    // ---- active: animated LED ring + glow ----
    vec3 col;
    if (rainbow > 0.5) {
        col = hsv2rgb(vec3(fract(ang + time * hueSpeed), 0.85, 1.0));
    } else {
        col = mix(color1, color2, 0.5 + 0.5 * sin(TAU * (ang * 2.0 + time * hueSpeed)));
    }

    // two "comets" chasing around the border
    float ph1 = fract(ang - time * chaseSpeed);
    float ph2 = fract(ang + 0.5 - time * chaseSpeed);
    float comet = pow(1.0 - ph1, 8.0) + pow(1.0 - ph2, 8.0);
    comet *= step(0.0001, chaseSpeed);
    float bright = (0.55 + 1.1 * comet) * brightness;

    if (ledCount > 0.5) {
        float cell = fract(ang * ledCount) - 0.5;
        float ledDot = 1.0 - smoothstep(0.18, 0.32, abs(cell));
        bright *= mix(0.25, 1.0, ledDot);
    }

    float ringCenter = borderW * 0.5 - 0.5;
    float ringA = 1.0 - smoothstep(borderW * 0.5 - 0.6, borderW * 0.5 + 0.6, abs(d - ringCenter));

    float glowA = 0.0;
    if (d > 0.0) {
        glowA = exp(-d / max(glow * 0.42, 0.5)) * glowStrength * (0.7 + 0.6 * comet);
        glowA *= 1.0 - smoothstep(glow * 0.75, glow, d);
    }

    vec3 hot = mix(col, vec3(1.0), clamp(comet * 0.25 * brightness, 0.0, 0.4));
    float ringV = ringA * min(bright, 1.2);
    vec3 activeRgb = hot * ringV + col * glowA;
    float activeA = clamp(ringV + glowA, 0.0, 1.0);
    activeRgb = min(activeRgb, vec3(activeA));

    // ---- inactive: thin static outline ----
    float inA = (1.0 - smoothstep(inactiveW * 0.5 - 0.5, inactiveW * 0.5 + 0.5, abs(d - inactiveW * 0.5 + 0.5))) * inactiveOpacity;
    float inG = 0.0;
    if (d > 0.0) {
        inG = exp(-d / max(glow * 0.35, 0.5)) * inactiveGlow;
        inG *= 1.0 - smoothstep(glow * 0.6, glow * 0.9, d);
    }
    inA = clamp(inA + inG, 0.0, 1.0);
    vec3 inRgb = inactiveColor * inA;

    vec4 outc = mix(vec4(inRgb, inA), vec4(activeRgb, activeA), activeLvl);
    fragColor = outc * opacity;
}
)";

LedBorderEffect::LedBorderEffect()
{
    m_clock.start();
    reconfigure(ReconfigureAll);

    connect(effects, &EffectsHandler::windowActivated, this, [this](EffectWindow *) {
        // fading is driven from prePaintScreen; kick a frame
        effects->addRepaintFull();
    });
    connect(effects, &EffectsHandler::windowDeleted, this, [this](EffectWindow *w) {
        m_activeLevel.remove(w);
    });
    connect(effects, &EffectsHandler::windowClosed, this, [this](EffectWindow *w) {
        repaintWindow(w);
        m_activeLevel.remove(w);
    });
    auto hook = [this](EffectWindow *w) {
        connect(w, &EffectWindow::windowFrameGeometryChanged, this, [this](EffectWindow *w, const RectF &old) {
            const qreal pad = m_glowSize + m_borderWidth + 4;
            effects->addRepaint(old.adjusted(-pad, -pad, pad, pad));
            repaintWindow(w);
        });
    };
    connect(effects, &EffectsHandler::windowAdded, this, hook);
    for (EffectWindow *w : effects->stackingOrder()) {
        hook(w);
    }
}

LedBorderEffect::~LedBorderEffect()
{
    effects->addRepaintFull();
}

void LedBorderEffect::reconfigure(ReconfigureFlags)
{
    KSharedConfig::openConfig(QStringLiteral("kwinrc"))->reparseConfiguration();
    const KConfigGroup g = KSharedConfig::openConfig(QStringLiteral("kwinrc"))->group(QStringLiteral("Effect-ledborder"));
    m_borderWidth = g.readEntry("BorderWidth", 3.0);
    m_brightness = g.readEntry("Brightness", 0.7);
    m_inactiveGlow = g.readEntry("InactiveGlow", 0.22);
    m_glowSize = g.readEntry("GlowSize", 26.0);
    m_radius = g.readEntry("Radius", 14.0);
    m_hueSpeed = g.readEntry("HueSpeed", 0.03);
    m_chaseSpeed = g.readEntry("ChaseSpeed", 0.12);
    m_glowStrength = g.readEntry("GlowStrength", 0.85);
    m_ledCount = g.readEntry("LedCount", 0);
    m_rainbow = g.readEntry("Rainbow", true);
    m_color1 = g.readEntry("Color1", QColor(0, 200, 255));
    m_color2 = g.readEntry("Color2", QColor(190, 60, 255));
    m_inactiveColor = g.readEntry("InactiveColor", QColor(170, 200, 255));
    m_inactiveWidth = g.readEntry("InactiveWidth", 1.0);
    m_inactiveOpacity = g.readEntry("InactiveOpacity", 0.45);
    m_maximized = g.readEntry("ShowOnMaximized", true);
    effects->addRepaintFull();
}

void LedBorderEffect::ensureShader()
{
    if (m_shader || m_shaderFailed) {
        return;
    }
    m_shader = ShaderManager::instance()->generateCustomShader(ShaderTrait::UniformColor, QByteArray(s_vertex), QByteArray(s_fragment));
    if (!m_shader) {
        qWarning() << "ledborder: failed to compile shader";
        m_shader.reset();
        m_shaderFailed = true;
    }
}

bool LedBorderEffect::wants(EffectWindow *w) const
{
    if (!w || w->isDeleted() || w->isMinimized() || w->isFullScreen()) {
        return false;
    }
    if (!(w->isNormalWindow() || w->isDialog())) {
        return false;
    }
    if (w->isSpecialWindow() || w->isPopupWindow() || w->isDesktop() || w->isDock()) {
        return false;
    }
    if (!m_maximized && w->frameGeometry() == effects->clientArea(MaximizeArea, w)) {
        return false;
    }
    return true;
}

RectF LedBorderEffect::outerRect(EffectWindow *w) const
{
    const qreal pad = m_glowSize + m_borderWidth + 4;
    return w->frameGeometry().adjusted(-pad, -pad, pad, pad);
}

void LedBorderEffect::repaintWindow(EffectWindow *w)
{
    effects->addRepaint(outerRect(w));
}

void LedBorderEffect::repaintRing(EffectWindow *w)
{
    const RectF frame = w->frameGeometry();
    const qreal in = std::max(m_radius, m_borderWidth) + 3;
    Region ring(outerRect(w).toAlignedRect());
    if (frame.width() > 2 * in && frame.height() > 2 * in) {
        ring = ring - Region(frame.adjusted(in, in, -in, -in).toRect());
    }
    effects->addRepaint(ring);
}

void LedBorderEffect::prePaintScreen(ScreenPrePaintData &data)
{
    const qint64 now = m_clock.elapsed();
    const qreal dt = m_lastFrameMs ? std::clamp((now - m_lastFrameMs) / 1000.0, 0.0, 0.1) : 0.0;
    m_lastFrameMs = now;

    EffectWindow *active = effects->activeWindow();
    const qreal step = dt / 0.25; // 250 ms cross-fade

    for (EffectWindow *w : effects->stackingOrder()) {
        if (!wants(w)) {
            continue;
        }
        const qreal target = (w == active) ? 1.0 : 0.0;
        qreal &lvl = m_activeLevel[w];
        if (lvl != target) {
            lvl = target > lvl ? std::min(target, lvl + step) : std::max(target, lvl - step);
            if (step == 0.0) {
                lvl = target;
            }
            repaintWindow(w);
        }
    }

    effects->prePaintScreen(data);
}

void LedBorderEffect::postPaintScreen()
{
    effects->postPaintScreen();

    // keep the LED animation running on the active window only
    EffectWindow *active = effects->activeWindow();
    if (active && wants(active) && active->isOnCurrentDesktop()) {
        repaintRing(active);
    }
    for (auto it = m_activeLevel.cbegin(); it != m_activeLevel.cend(); ++it) {
        if (it.value() > 0.0 && it.value() < 1.0) {
            repaintWindow(it.key());
        }
    }
}

bool LedBorderEffect::paintWindow(const RenderTarget &renderTarget, const RenderViewport &viewport, EffectWindow *w, int mask, const Region &deviceRegion, WindowPaintData &data)
{
    if (!effects->paintWindow(renderTarget, viewport, w, mask, deviceRegion, data)) {
        return false;
    }
    if (!wants(w) || deviceRegion.isEmpty()) {
        return true;
    }
    const qreal opacity = data.opacity();
    if (opacity <= 0.01) {
        return true;
    }
    ensureShader();
    if (!m_shader) {
        return true;
    }

    const qreal level = m_activeLevel.value(w, w == effects->activeWindow() ? 1.0 : 0.0);
    if (level <= 0.0 && m_inactiveOpacity <= 0.0) {
        return true;
    }

    // window rect in logical coords, honouring simple translate/scale transforms
    RectF frame = w->frameGeometry();
    if (mask & PAINT_WINDOW_TRANSFORMED) {
        frame = RectF(frame.x() + data.xTranslation(), frame.y() + data.yTranslation(),
                      frame.width() * data.xScale(), frame.height() * data.yScale());
    }

    const qreal s = viewport.scale();
    const qreal pad = (m_glowSize + m_borderWidth + 4) * s;
    const RectF r(frame.x() * s, frame.y() * s, frame.width() * s, frame.height() * s);
    const RectF q = r.adjusted(-pad, -pad, pad, pad);

    const QList<QVector2D> verts{
        {float(q.left()), float(q.top())},
        {float(q.right()), float(q.top())},
        {float(q.right()), float(q.bottom())},
        {float(q.right()), float(q.bottom())},
        {float(q.left()), float(q.bottom())},
        {float(q.left()), float(q.top())},
    };

    const qreal t = std::fmod(m_clock.elapsed() / 1000.0, 3600.0 * 10);

    ShaderBinder binder(m_shader.get());
    GLShader *sh = binder.shader();
    sh->setUniform(GLShader::Mat4Uniform::ModelViewProjectionMatrix, viewport.projectionMatrix());
    sh->setUniform("rectPx", QVector4D(r.x(), r.y(), r.width(), r.height()));
    sh->setUniform("radius", float(m_radius * s));
    sh->setUniform("borderW", float(m_borderWidth * s));
    sh->setUniform("glow", float(m_glowSize * s));
    sh->setUniform("time", float(t));
    sh->setUniform("activeLvl", float(level));
    sh->setUniform("opacity", float(opacity));
    sh->setUniform("hueSpeed", float(m_hueSpeed));
    sh->setUniform("chaseSpeed", float(m_chaseSpeed));
    sh->setUniform("glowStrength", float(m_glowStrength));
    sh->setUniform("ledCount", float(m_ledCount));
    sh->setUniform("rainbow", m_rainbow ? 1.0f : 0.0f);
    sh->setUniform("color1", QVector3D(m_color1.redF(), m_color1.greenF(), m_color1.blueF()));
    sh->setUniform("color2", QVector3D(m_color2.redF(), m_color2.greenF(), m_color2.blueF()));
    sh->setUniform("inactiveColor", QVector3D(m_inactiveColor.redF(), m_inactiveColor.greenF(), m_inactiveColor.blueF()));
    sh->setUniform("inactiveW", float(m_inactiveWidth * s));
    sh->setUniform("inactiveOpacity", float(m_inactiveOpacity));
    sh->setUniform("inactiveGlow", float(m_inactiveGlow));
    sh->setUniform("brightness", float(m_brightness));

    GLVertexBuffer *vbo = GLVertexBuffer::streamingBuffer();
    vbo->reset();
    vbo->setVertices(verts);

    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_SCISSOR_TEST);
    const QSize targetSize = renderTarget.size();
    vbo->bindArrays();
    for (const Rect &deviceRect : deviceRegion.rects()) {
        const auto b = viewport.transform().map(deviceRect, renderTarget.transformedSize());
        glScissor(b.x(), targetSize.height() - (b.y() + b.height()), b.width(), b.height());
        vbo->draw(GL_TRIANGLES, 0, 6);
    }
    vbo->unbindArrays();
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);

    return true;
}

} // namespace KWin
