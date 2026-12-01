// Settings page for the LED Window Borders effect
// (System Settings -> Window Management -> Desktop Effects -> LED Window Borders -> configure)
#include <KCModule>
#include <KConfigGroup>
#include <KPluginFactory>
#include <KSharedConfig>

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

namespace
{

struct Preset {
    const char *name;
    bool rainbow;
    QColor c1, c2;
    double brightness, borderWidth, chase, hue, glowSize, glowStrength;
    int leds;
    QColor inactive;
    double inactiveOpacity, inactiveGlow;
};

// name, rainbow, color1, color2, brightness, width, chase, hue, glowSize, glowStr, leds, inactiveColor, inOpacity, inGlow
const Preset s_presets[] = {
    {"Calm rainbow", true, {0, 200, 255}, {190, 60, 255}, 0.70, 3, 0.12, 0.03, 26, 0.85, 0, {170, 200, 255}, 0.45, 0.22},
    {"Rainbow party", true, {0, 200, 255}, {190, 60, 255}, 1.00, 3, 0.40, 0.12, 30, 1.00, 0, {170, 200, 255}, 0.50, 0.25},
    {"LED strip", true, {0, 200, 255}, {190, 60, 255}, 0.90, 3, 0.15, 0.05, 24, 0.80, 140, {170, 200, 255}, 0.45, 0.20},
    {"Neon cyberpunk", false, {0, 230, 255}, {255, 40, 200}, 0.85, 3, 0.25, 0.08, 30, 1.00, 0, {150, 120, 255}, 0.45, 0.25},
    {"Ice", false, {220, 240, 255}, {70, 150, 255}, 0.60, 2, 0.08, 0.04, 22, 0.80, 0, {170, 200, 255}, 0.40, 0.18},
    {"Fire", false, {255, 70, 0}, {255, 200, 40}, 0.80, 3, 0.20, 0.10, 28, 0.90, 0, {255, 190, 150}, 0.40, 0.18},
    {"Matrix", false, {0, 255, 90}, {0, 120, 40}, 0.75, 2, 0.18, 0.06, 24, 0.85, 90, {140, 255, 170}, 0.35, 0.15},
    {"Minimal (no motion)", false, {90, 170, 255}, {90, 170, 255}, 0.60, 2, 0.00, 0.00, 14, 0.50, 0, {170, 200, 255}, 0.30, 0.00},
};

class ColorButton : public QPushButton
{
public:
    explicit ColorButton(QWidget *parent = nullptr)
        : QPushButton(parent)
    {
        setFixedWidth(80);
        connect(this, &QPushButton::clicked, this, [this] {
            const QColor c = QColorDialog::getColor(m_color, this);
            if (c.isValid()) {
                setColor(c);
                if (onChange) {
                    onChange();
                }
            }
        });
    }
    void setColor(const QColor &c)
    {
        m_color = c;
        setStyleSheet(QStringLiteral("background-color: %1; border: 1px solid palette(mid); border-radius: 4px; min-height: 22px;").arg(c.name()));
    }
    QColor color() const { return m_color; }
    std::function<void()> onChange;

private:
    QColor m_color;
};

// slider 0..100 mapped to [lo, hi] with a value label
class ValueSlider : public QWidget
{
public:
    ValueSlider(double lo, double hi, int decimals, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_lo(lo)
        , m_hi(hi)
        , m_dec(decimals)
    {
        auto *l = new QHBoxLayout(this);
        l->setContentsMargins(0, 0, 0, 0);
        m_slider = new QSlider(Qt::Horizontal, this);
        m_slider->setRange(0, 1000);
        m_label = new QLabel(this);
        m_label->setMinimumWidth(48);
        l->addWidget(m_slider, 1);
        l->addWidget(m_label);
        connect(m_slider, &QSlider::valueChanged, this, [this] {
            m_label->setText(QString::number(value(), 'f', m_dec));
            if (onChange) {
                onChange();
            }
        });
    }
    double value() const { return m_lo + (m_hi - m_lo) * m_slider->value() / 1000.0; }
    void setValue(double v)
    {
        m_slider->setValue(qRound((std::clamp(v, m_lo, m_hi) - m_lo) / (m_hi - m_lo) * 1000.0));
        m_label->setText(QString::number(value(), 'f', m_dec));
    }
    std::function<void()> onChange;

private:
    QSlider *m_slider;
    QLabel *m_label;
    double m_lo, m_hi;
    int m_dec;
};

} // namespace

class LedBorderConfig : public KCModule
{
    Q_OBJECT
public:
    LedBorderConfig(QObject *parent, const KPluginMetaData &data)
        : KCModule(parent, data)
    {
        auto *root = new QVBoxLayout(widget());

        // presets
        auto *presetRow = new QHBoxLayout;
        presetRow->addWidget(new QLabel(QStringLiteral("Preset:")));
        m_preset = new QComboBox;
        for (const Preset &p : s_presets) {
            m_preset->addItem(QString::fromUtf8(p.name));
        }
        m_preset->addItem(QStringLiteral("Custom"));
        presetRow->addWidget(m_preset, 1);
        root->addLayout(presetRow);
        connect(m_preset, &QComboBox::activated, this, [this](int i) {
            if (i >= 0 && i < int(std::size(s_presets))) {
                applyPreset(s_presets[i]);
            }
        });

        // focused window
        auto *focused = new QGroupBox(QStringLiteral("Focused window (animated)"));
        auto *ff = new QFormLayout(focused);
        m_style = new QComboBox;
        m_style->addItems({QStringLiteral("Rainbow"), QStringLiteral("Two colours")});
        ff->addRow(QStringLiteral("Style:"), m_style);
        auto *colors = new QHBoxLayout;
        m_c1 = new ColorButton;
        m_c2 = new ColorButton;
        colors->addWidget(m_c1);
        colors->addWidget(m_c2);
        colors->addStretch();
        ff->addRow(QStringLiteral("Colours:"), colors);
        m_brightness = new ValueSlider(0.1, 1.5, 2);
        ff->addRow(QStringLiteral("Brightness:"), m_brightness);
        m_width = new ValueSlider(1, 10, 1);
        ff->addRow(QStringLiteral("Ring width (px):"), m_width);
        m_chase = new ValueSlider(0, 1, 2);
        ff->addRow(QStringLiteral("Chase speed (laps/s):"), m_chase);
        m_hue = new ValueSlider(0, 0.5, 3);
        ff->addRow(QStringLiteral("Colour shift speed:"), m_hue);
        m_leds = new QSpinBox;
        m_leds->setRange(0, 400);
        m_leds->setSpecialValueText(QStringLiteral("Smooth (no dots)"));
        ff->addRow(QStringLiteral("LED dots:"), m_leds);
        m_glowSize = new ValueSlider(0, 60, 0);
        ff->addRow(QStringLiteral("Glow size (px):"), m_glowSize);
        m_glowStrength = new ValueSlider(0, 1.5, 2);
        ff->addRow(QStringLiteral("Glow strength:"), m_glowStrength);
        root->addWidget(focused);

        // other windows
        auto *others = new QGroupBox(QStringLiteral("Other windows (still)"));
        auto *of = new QFormLayout(others);
        m_inColor = new ColorButton;
        of->addRow(QStringLiteral("Colour:"), m_inColor);
        m_inOpacity = new ValueSlider(0, 1, 2);
        of->addRow(QStringLiteral("Outline opacity:"), m_inOpacity);
        m_inWidth = new ValueSlider(0.5, 6, 1);
        of->addRow(QStringLiteral("Outline width (px):"), m_inWidth);
        m_inGlow = new ValueSlider(0, 1, 2);
        of->addRow(QStringLiteral("Glow strength:"), m_inGlow);
        root->addWidget(others);

        // general
        auto *general = new QGroupBox(QStringLiteral("General"));
        auto *gf = new QFormLayout(general);
        m_radius = new ValueSlider(0, 40, 0);
        gf->addRow(QStringLiteral("Corner radius (px):"), m_radius);
        m_maximized = new QCheckBox(QStringLiteral("Also on maximized windows"));
        gf->addRow(QString(), m_maximized);
        root->addWidget(general);
        root->addStretch();

        // any edit -> Custom + mark changed
        auto changed = [this] {
            if (!m_loading) {
                m_preset->setCurrentIndex(m_preset->count() - 1);
                setNeedsSave(true);
            }
        };
        for (ValueSlider *s : {m_brightness, m_width, m_chase, m_hue, m_glowSize, m_glowStrength, m_inOpacity, m_inWidth, m_inGlow, m_radius}) {
            s->onChange = changed;
        }
        for (ColorButton *b : {m_c1, m_c2, m_inColor}) {
            b->onChange = changed;
        }
        connect(m_style, &QComboBox::currentIndexChanged, this, [this, changed] {
            updateEnabled();
            changed();
        });
        connect(m_leds, &QSpinBox::valueChanged, this, changed);
        connect(m_maximized, &QCheckBox::toggled, this, changed);
    }

    void load() override
    {
        m_loading = true;
        const KConfigGroup g = group();
        m_style->setCurrentIndex(g.readEntry("Rainbow", true) ? 0 : 1);
        m_c1->setColor(g.readEntry("Color1", QColor(0, 200, 255)));
        m_c2->setColor(g.readEntry("Color2", QColor(190, 60, 255)));
        m_brightness->setValue(g.readEntry("Brightness", 0.7));
        m_width->setValue(g.readEntry("BorderWidth", 3.0));
        m_chase->setValue(g.readEntry("ChaseSpeed", 0.12));
        m_hue->setValue(g.readEntry("HueSpeed", 0.03));
        m_leds->setValue(g.readEntry("LedCount", 0));
        m_glowSize->setValue(g.readEntry("GlowSize", 26.0));
        m_glowStrength->setValue(g.readEntry("GlowStrength", 0.85));
        m_inColor->setColor(g.readEntry("InactiveColor", QColor(170, 200, 255)));
        m_inOpacity->setValue(g.readEntry("InactiveOpacity", 0.45));
        m_inWidth->setValue(g.readEntry("InactiveWidth", 1.0));
        m_inGlow->setValue(g.readEntry("InactiveGlow", 0.22));
        m_radius->setValue(g.readEntry("Radius", 14.0));
        m_maximized->setChecked(g.readEntry("ShowOnMaximized", true));
        const QString preset = g.readEntry("Preset", QStringLiteral("Calm rainbow"));
        const int idx = m_preset->findText(preset);
        m_preset->setCurrentIndex(idx >= 0 ? idx : m_preset->count() - 1);
        updateEnabled();
        m_loading = false;
        setNeedsSave(false);
    }

    void save() override
    {
        KConfigGroup g = group();
        g.writeEntry("Preset", m_preset->currentText());
        g.writeEntry("Rainbow", m_style->currentIndex() == 0);
        g.writeEntry("Color1", m_c1->color());
        g.writeEntry("Color2", m_c2->color());
        g.writeEntry("Brightness", m_brightness->value());
        g.writeEntry("BorderWidth", m_width->value());
        g.writeEntry("ChaseSpeed", m_chase->value());
        g.writeEntry("HueSpeed", m_hue->value());
        g.writeEntry("LedCount", m_leds->value());
        g.writeEntry("GlowSize", m_glowSize->value());
        g.writeEntry("GlowStrength", m_glowStrength->value());
        g.writeEntry("InactiveColor", m_inColor->color());
        g.writeEntry("InactiveOpacity", m_inOpacity->value());
        g.writeEntry("InactiveWidth", m_inWidth->value());
        g.writeEntry("InactiveGlow", m_inGlow->value());
        g.writeEntry("Radius", m_radius->value());
        g.writeEntry("ShowOnMaximized", m_maximized->isChecked());
        g.sync();

        auto msg = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"), QStringLiteral("/Effects"),
                                                  QStringLiteral("org.kde.kwin.Effects"), QStringLiteral("reconfigureEffect"));
        msg << QStringLiteral("ledborder");
        QDBusConnection::sessionBus().send(msg);
        setNeedsSave(false);
    }

    void defaults() override
    {
        applyPreset(s_presets[0]);
        m_radius->setValue(14);
        m_maximized->setChecked(true);
    }

private:
    static KConfigGroup group()
    {
        return KSharedConfig::openConfig(QStringLiteral("kwinrc"))->group(QStringLiteral("Effect-ledborder"));
    }

    void applyPreset(const Preset &p)
    {
        m_loading = true;
        m_style->setCurrentIndex(p.rainbow ? 0 : 1);
        m_c1->setColor(p.c1);
        m_c2->setColor(p.c2);
        m_brightness->setValue(p.brightness);
        m_width->setValue(p.borderWidth);
        m_chase->setValue(p.chase);
        m_hue->setValue(p.hue);
        m_leds->setValue(p.leds);
        m_glowSize->setValue(p.glowSize);
        m_glowStrength->setValue(p.glowStrength);
        m_inColor->setColor(p.inactive);
        m_inOpacity->setValue(p.inactiveOpacity);
        m_inGlow->setValue(p.inactiveGlow);
        m_preset->setCurrentText(QString::fromUtf8(p.name));
        updateEnabled();
        m_loading = false;
        setNeedsSave(true);
    }

    void updateEnabled()
    {
        const bool two = m_style->currentIndex() == 1;
        m_c1->setEnabled(two);
        m_c2->setEnabled(two);
    }

    bool m_loading = false;
    QComboBox *m_preset, *m_style;
    ColorButton *m_c1, *m_c2, *m_inColor;
    ValueSlider *m_brightness, *m_width, *m_chase, *m_hue, *m_glowSize, *m_glowStrength;
    ValueSlider *m_inOpacity, *m_inWidth, *m_inGlow, *m_radius;
    QSpinBox *m_leds;
    QCheckBox *m_maximized;
};

K_PLUGIN_CLASS(LedBorderConfig)

#include "ledborder_config.moc"
