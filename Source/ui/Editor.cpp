#include "Editor.h"
#include "BinaryData.h"

namespace prx
{
namespace col
{
    const juce::Colour bg { 0xff0c0b10 }, panel { 0xff17161d }, edge { 0xff34313f }, field { 0xff0e0d13 },
                       violet { 0xffa347ff }, violetDim { 0xff5b2a96 }, cyan { 0xff35d3ff }, text { 0xfff1eef8 }, dim { 0xff8d879b };
}
// El diseño usa las coordenadas de la imagen de referencia
constexpr int designW = 1672, designH = 941;

static void drawText (juce::Graphics& g, const juce::String& s, int cx, int cy, float size,
                      juce::Colour c = col::text, bool bold = true)
{
    g.setColour (c);
    g.setFont (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    g.drawText (s, cx - 100, cy - 12, 200, 24, juce::Justification::centred);
}

class Look : public juce::LookAndFeel_V4
{
public:
    Look()
    {
        setColour (juce::Slider::textBoxTextColourId, col::text);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, col::violetDim);
        setColour (juce::ComboBox::textColourId, col::text);
        setColour (juce::ComboBox::arrowColourId, col::text);
        setColour (juce::PopupMenu::backgroundColourId, col::panel);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::violetDim);
        setColour (juce::TooltipWindow::backgroundColourId, col::field);
    }
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const auto accent = juce::Colour ((juce::uint32) (juce::int64) s.getProperties().getWithDefault ("accent", (juce::int64) col::violet.getARGB()));
        const float r = (float) juce::jmin (w, h) * 0.5f - 3.f;
        const juce::Point<float> c ((float) x + (float) w * 0.5f, (float) y + (float) h * 0.5f);
        const float angle = a0 + pos * (a1 - a0), th = juce::jmax (3.f, r * 0.11f);
        juce::Path back, value;
        back.addCentredArc (c.x, c.y, r, r, 0, a0, a1, true);
        value.addCentredArc (c.x, c.y, r, r, 0, a0, angle, true);
        const juce::PathStrokeType stroke (th * 0.75f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (juce::Colour (0xff2a2733)); g.strokePath (back, stroke);
        g.setColour (accent.withAlpha (0.14f)); g.strokePath (value, juce::PathStrokeType (th * 3.2f));
        g.setColour (accent.withAlpha (0.30f)); g.strokePath (value, juce::PathStrokeType (th * 1.8f));
        g.setColour (accent.brighter (0.3f)); g.strokePath (value, stroke);

        const float k = r - th * 1.6f;
        const bool metal = s.getWidth() > 100;          // perilla principal
        juce::Path dome; dome.addEllipse (c.x - k, c.y - k, k * 2, k * 2);
        juce::DropShadow (juce::Colours::black.withAlpha (0.75f), 10, { 0, 5 }).drawForPath (g, dome);
        juce::ColourGradient face (juce::Colour (metal ? 0xfff5f3fa : 0xff4a4458), c.x - k * 0.5f, c.y - k * 0.6f,
                                   juce::Colour (metal ? 0xff77728a : 0xff131119), c.x + k * 0.6f, c.y + k, true);
        g.setGradientFill (face); g.fillPath (dome);
        g.setColour (juce::Colours::white.withAlpha (0.18f)); g.strokePath (dome, juce::PathStrokeType (1.f));
        g.setColour (metal ? juce::Colour (0xff2a1650) : juce::Colour (0xfff3e8ff));
        g.drawLine ({ c.getPointOnCircumference (k * 0.45f, angle), c.getPointOnCircumference (k * 0.85f, angle) }, 3.f);
    }
    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&) override
    {
        auto r = juce::Rectangle<float> (0.5f, 0.5f, (float) w - 1, (float) h - 1);
        g.setColour (col::field); g.fillRoundedRectangle (r, 7);
        g.setColour (col::edge); g.drawRoundedRectangle (r, 7, 1);
        juce::Path p; const float ax = (float) w - 17, ay = (float) h * 0.5f - 2;
        p.startNewSubPath (ax - 4, ay); p.lineTo (ax, ay + 4); p.lineTo (ax + 4, ay);
        g.setColour (col::text); g.strokePath (p, juce::PathStrokeType (1.6f));
    }
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.5f);
        const bool isBypass = b.getProperties().contains ("bypass");
        const bool active = isBypass && ! b.getToggleState();      // iluminado = módulo activo
        g.setColour (down || (! isBypass && b.getToggleState()) ? col::violetDim : over ? juce::Colour (0xff24212d) : col::field);
        g.fillRoundedRectangle (r, 8);
        if (active) { g.setColour (col::violet.withAlpha (0.25f)); g.drawRoundedRectangle (r, 8, 3.5f); }
        g.setColour (active ? col::violet : col::edge); g.drawRoundedRectangle (r, 8, 1.2f);
    }
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        const bool off = b.getProperties().contains ("bypass") && b.getToggleState();
        g.setColour (off ? col::dim : col::text);
        g.setFont (juce::FontOptions (b.getProperties().contains ("bypass") ? 12.5f : 15.f, juce::Font::bold));
        g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (15.f, juce::Font::bold); }
    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (juce::FontOptions (s.getWidth() > 100 ? 18.f : 15.f, juce::Font::bold));
        l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        return l;
    }
};

//==============================================================================
struct Knob : juce::Component
{
    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    std::unique_ptr<APVTS::SliderAttachment> att;
    juce::String caption;
    Knob (APVTS& s, const juce::String& id, const juce::String& cap, const juce::String& tip) : caption (cap)
    {
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        slider.setTooltip (tip);
        slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (slider);
        att = std::make_unique<APVTS::SliderAttachment> (s, id, slider);
        if (auto* p = s.getParameter (id))
            slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    }
    void resized() override
    {
        const int cap = caption.isEmpty() ? 0 : 17;
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, getWidth(), 20);
        slider.setBounds (0, 0, getWidth(), getHeight() - cap);
    }
    void paint (juce::Graphics& g) override
    {
        if (caption.isNotEmpty()) drawText (g, caption, getWidth() / 2, getHeight() - 9, 14.f, col::text, false);
    }
};

struct Choice : juce::ComboBox
{
    std::unique_ptr<APVTS::ComboBoxAttachment> att;
    Choice (APVTS& s, const juce::String& id, const juce::String& tip)
    {
        addItemList (static_cast<juce::AudioParameterChoice*> (s.getParameter (id))->choices, 1);
        setTooltip (tip);
        att = std::make_unique<APVTS::ComboBoxAttachment> (s, id, *this);
    }
};

struct Toggle : juce::TextButton
{
    std::unique_ptr<APVTS::ButtonAttachment> att;
    Toggle (APVTS& s, const juce::String& id, const juce::String& text, const juce::String& tip, bool bypass = false) : juce::TextButton (text)
    {
        setClickingTogglesState (true);
        setTooltip (tip);
        if (bypass) getProperties().set ("bypass", true);
        att = std::make_unique<APVTS::ButtonAttachment> (s, id, *this);
    }
};

/** Controles adicionales de un módulo (botón "···"). */
struct Extras : juce::Component
{
    juce::OwnedArray<juce::Component> items;
    juce::StringArray titles;
    Extras (APVTS& s, const juce::StringArray& ids)
    {
        for (auto& id : ids)
        {
            auto* p = s.getParameter (id);
            const auto name = p->getName (64);
            juce::Component* c;
            if (dynamic_cast<juce::AudioParameterChoice*> (p))    c = new Choice (s, id, name);
            else if (dynamic_cast<juce::AudioParameterBool*> (p)) c = new Toggle (s, id, name.replace ("Nota ", ""), name);
            else                                                  c = new Knob (s, id, {}, name);
            addAndMakeVisible (items.add (c));
            titles.add (name);
        }
        const int cols = juce::jmin (5, items.size());
        setSize (cols * 130, ((items.size() + cols - 1) / cols) * 122);
    }
    juce::Rectangle<int> cell (int i) const
    {
        const int cols = getWidth() / 130;
        return { (i % cols) * 130, (i / cols) * 122, 130, 122 };
    }
    void resized() override
    {
        for (int i = 0; i < items.size(); ++i)
        {
            auto r = cell (i).withTrimmedTop (22);
            if (dynamic_cast<Knob*> (items[i])) items[i]->setBounds (r.reduced (20, 2));
            else items[i]->setBounds (r.withSizeKeepingCentre (112, 32));
        }
    }
    void paint (juce::Graphics& g) override
    {
        for (int i = 0; i < items.size(); ++i)
        {
            g.setColour (col::text); g.setFont (juce::FontOptions (12.f));
            g.drawFittedText (titles[i], cell (i).removeFromTop (22), juce::Justification::centred, 1);
        }
    }
};

//==============================================================================
struct EqGraph : juce::Component, juce::SettableTooltipClient
{
    Processor& proc; int drag = -1;
    const char* freqIds[4] { "eq_hpf", "eq_low_freq", "eq_mid_freq", "eq_lpf" };
    const char* gainIds[4] { nullptr, "eq_low_gain", "eq_mid_gain", nullptr };
    const char* qIds[4] { "eq_hpf_q", "eq_low_q", "eq_mid_q", "eq_lpf_q" };
    explicit EqGraph (Processor& p) : proc (p) { setTooltip (U ("Arrastra los puntos (frecuencia y ganancia). Rueda del mouse: Q.")); }
    juce::RangedAudioParameter* par (const char* id) const { return proc.apvts.getParameter (id); }
    float value (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    float xOf (float f) const { return (float) getWidth() * std::log (f / 20.f) / std::log (1000.f); }
    float fOf (float x) const { return 20.f * std::pow (1000.f, x / (float) getWidth()); }
    float yOf (float db) const { return (float) getHeight() * (0.5f - db / 34.f); }
    juce::Point<float> point (int i) const { return { xOf (value (freqIds[i])), yOf (gainIds[i] ? value (gainIds[i]) : 0.f) }; }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::field);
        g.setColour (juce::Colour (0xff262430));
        for (float db : { -12.f, 0.f, 12.f }) g.drawHorizontalLine ((int) yOf (db), 0, (float) getWidth());
        for (float f : { 100.f, 500.f, 2000.f, 8000.f }) g.drawVerticalLine ((int) xOf (f), 0, (float) getHeight());
        juce::Path p;
        for (int x = 0; x <= getWidth(); x += 2)
        {
            const float y = juce::jlimit (-2.f, (float) getHeight() + 2, yOf (proc.eq.responseDb (fOf ((float) x))));
            x == 0 ? p.startNewSubPath (0, y) : p.lineTo ((float) x, y);
        }
        auto fill = p; fill.lineTo ((float) getWidth(), (float) getHeight()); fill.lineTo (0, (float) getHeight()); fill.closeSubPath();
        g.setGradientFill ({ col::violet.withAlpha (0.35f), 0, 0, col::violet.withAlpha (0.03f), 0, (float) getHeight(), false });
        g.fillPath (fill);
        g.setColour (col::violet); g.strokePath (p, juce::PathStrokeType (2.4f));
        for (int i = 0; i < 4; ++i)
        {
            const auto c = point (i);
            g.setColour (col::violet.withAlpha (0.35f)); g.fillEllipse (c.x - 9, c.y - 9, 18, 18);
            g.setColour (col::text); g.fillEllipse (c.x - 4, c.y - 4, 8, 8);
        }
    }
    int hit (juce::Point<float> pos) const
    {
        for (int i = 0; i < 4; ++i) if (point (i).getDistanceFrom (pos) < 16) return i;
        return -1;
    }
    void set (const char* id, float v) { if (auto* p = par (id)) p->setValueNotifyingHost (p->convertTo0to1 (p->getNormalisableRange().getRange().clipValue (v))); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        drag = hit (e.position);
        if (drag < 0) return;
        par (freqIds[drag])->beginChangeGesture();
        if (gainIds[drag]) par (gainIds[drag])->beginChangeGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (drag < 0) return;
        set (freqIds[drag], fOf (e.position.x));
        if (gainIds[drag]) set (gainIds[drag], (0.5f - e.position.y / (float) getHeight()) * 34.f);
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (drag < 0) return;
        par (freqIds[drag])->endChangeGesture();
        if (gainIds[drag]) par (gainIds[drag])->endChangeGesture();
        drag = -1;
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (int i = hit (e.position); i >= 0) set (qIds[i], value (qIds[i]) * std::pow (2.f, w.deltaY));
    }
};

struct StepGrid : juce::Component, juce::SettableTooltipClient
{
    Processor& proc;
    explicit StepGrid (Processor& p) : proc (p) { setTooltip (U ("Patrón rítmico: clic para activar o silenciar cada paso.")); }
    juce::RangedAudioParameter* step (int i) const { return proc.apvts.getParameter ("fgate_step" + juce::String (i)); }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::field);
        const float w = (float) getWidth() / 16.f, h = (float) getHeight();
        for (int i = 0; i < 16; ++i)
        {
            const bool on = step (i)->getValue() > 0.5f, now = proc.fgate.currentStep.load() == i;
            const float bh = on ? h * 0.75f : h * 0.1f;
            g.setColour ((now ? col::violet.brighter (0.7f) : col::violet).withAlpha (on ? 0.9f : 0.4f));
            g.fillRect ((float) i * w + 0.5f, h - bh - 3, w - 1.5f, bh);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        auto* p = step (juce::jlimit (0, 15, e.x * 16 / getWidth()));
        p->beginChangeGesture(); p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.f : 1.f); p->endChangeGesture();
    }
};

//==============================================================================
struct Move { juce::Rectangle<int> from; juce::Point<int> by; };
static const Move moves[] {
    { {19,15,1633,83}, {} },      { {19,110,320,260}, {} },      { {349,110,350,260}, {} },
    { {709,110,360,260}, {} },    { {1079,110,573,261}, {} },
    { {424,380,534,198}, {-405,0} }, { {19,380,394,198}, {544,0} },   // multibanda, de-esser
    { {969,380,337,198}, {-2,0} },   { {1317,381,335,198}, {-3,0} },  // saturator, exciter
    { {19,757,623,162}, {0,-168} },  { {653,757,576,162}, {0,-168} }, { {1240,757,412,162}, {0,-168} }, // space
    { {19,589,438,157}, {0,172} },   { {469,589,465,157}, {0,172} },  { {945,590,707,157}, {0,171} } }; // creative FX
static juce::Point<int> moveFor (juce::Point<int> c)
{
    for (auto& m : moves) if (m.from.contains (c)) return m.by;
    return {};
}

class Rack : public juce::Component, private juce::Timer
{
public:
    explicit Rack (Processor& p) : proc (p), graph (p), steps (p)
    {
        auto& s = p.apvts;
        // Cabecera
        button ("<", { 290, 41, 36, 38 }, U ("Preset anterior"), [this] { stepPreset (-1); });
        button (">", { 328, 41, 36, 38 }, U ("Preset siguiente"), [this] { stepPreset (1); });
        for (int i = 0; i < (int) factoryPresets().size(); ++i) presets.addItem (factoryPresets()[(size_t) i].name, i + 1);
        presets.onChange = [this] { if (presets.getSelectedId() > 0) proc.loadFactory (presets.getSelectedId() - 1); };
        place (presets, { 389, 41, 288, 40 });
        button ("Save", { 706, 41, 76, 36 }, U ("Guardar preset de usuario"), [this] { choose (true); });
        button ("Load", { 805, 41, 76, 36 }, U ("Cargar preset desde archivo"), [this] { choose (false); });
        button ("Init", { 903, 41, 78, 36 }, U ("Volver a los valores iniciales"), [this] { proc.initialise(); });
        add<Toggle> ({ 1485, 36, 147, 43 }, s, "bypass_all", "BYPASS ALL", U ("Desactiva todo el procesamiento sin cambiar ajustes"));

        // Bypass y controles extra: { botón bypass, botón extra }
        const juce::Point<int> bp[numModules] { {249,122},{611,122},{980,122},{1566,121},{290,393},{872,392},{1218,392},{1564,392},{371,601},{849,601},{1564,601},{554,768},{1141,768} };
        const juce::StringArray extra[numModules] {
            {}, { "gate_hold" },
            { "tune_speed", "tune_note0", "tune_note1", "tune_note2", "tune_note3", "tune_note4", "tune_note5", "tune_note6", "tune_note7", "tune_note8", "tune_note9", "tune_note10", "tune_note11" },
            { "eq_hpf_slope", "eq_hpf_q", "eq_low_gain", "eq_low_q", "eq_mid_gain", "eq_mid_q", "eq_lpf_slope", "eq_lpf_q" },
            { "deess_freq" },
            { "comp_x1", "comp_x2", "comp_low_attack", "comp_low_release", "comp_low_makeup", "comp_mid_attack", "comp_mid_release", "comp_mid_makeup", "comp_high_attack", "comp_high_release", "comp_high_makeup" },
            { "sat_mix", "sat_out" }, { "exc_amount", "exc_out" }, { "flg_mix" }, { "dist_tone", "dist_mix", "dist_out" },
            { "fgate_sync", "fgate_ms", "fgate_attack", "fgate_release" },
            { "rev_predelay", "rev_size" }, { "dly_ms", "dly_tone", "dly_pingpong", "dly_width" } };
        for (int i = 0; i < numModules; ++i)
        {
            add<Toggle> ({ bp[i].x, bp[i].y, 68, 25 }, s, juce::String (moduleIds[i]) + "_bypass", "BYPASS", U ("Bypass del módulo"), true);
            if (! extra[i].isEmpty())
            {
                const juce::Rectangle<int> r (bp[i].x - 36, bp[i].y, 30, 25);
                const auto ids = extra[i];
                button (U ("···"), r, U ("Más controles de este módulo"), [this, ids, r]
                {
                    auto content = std::make_unique<Extras> (proc.apvts, ids);
                    content->setLookAndFeel (&getLookAndFeel());
                    juce::CallOutBox::launchAsynchronously (std::move (content), getEditorArea (r), getParentComponent());
                });
            }
        }

        // Mic gain, gate
        knob ("mic_gain", {}, { 56, 164, 126, 144 }, U ("Ganancia de entrada"));
        knob ("gate_thresh", "Threshold", { 376, 184, 110, 144 }, U ("Nivel bajo el que se cierra la puerta"));
        knob ("gate_attack", "Attack", { 504, 198, 84, 124 }, U ("Tiempo de apertura"));
        knob ("gate_release", "Release", { 601, 198, 84, 124 }, U ("Tiempo de cierre"));
        // Vox-Tune
        add<Choice> ({ 896, 162, 62, 32 }, s, "tune_key", U ("Tonalidad"));
        add<Choice> ({ 962, 162, 96, 32 }, s, "tune_scale", U ("Escala"));
        knob ("tune_amount", "Intensidad", { 741, 188, 120, 148 }, U ("Cuánto se corrige hacia la nota"));
        knob ("tune_human", "Humanizer", { 888, 214, 82, 118 }, U ("Conserva naturalidad en notas largas"));
        knob ("tune_vibrato", "Vibrato", { 980, 214, 82, 118 }, U ("Vibrato añadido en notas sostenidas"));
        // EQ
        place (graph, { 1149, 156, 473, 117 });
        const char* eqIds[] { "eq_hpf", "eq_low_freq", "eq_mid_freq", "eq_lpf" };
        const int eqX[] { 1192, 1319, 1452, 1580 };
        for (int i = 0; i < 4; ++i) knob (eqIds[i], {}, { eqX[i] - 40, 294, 80, 70 }, U ("Frecuencia de la banda"));
        // De-esser, multibanda
        knob ("deess_thresh", "Threshold", { 70, 442, 96, 126 }, U ("Nivel de detección de sibilancia"));
        knob ("deess_range", "Range", { 209, 442, 96, 126 }, U ("Reducción máxima"));
        const char* bands[] { "low", "mid", "high" };
        const int bx[] { 527, 683, 839 };
        for (int i = 0; i < 3; ++i)
        {
            const juce::String id = "comp_" + juce::String (bands[i]);
            auto& r = knob (id + "_ratio", {}, { bx[i] - 42, 442, 84, 80 }, "Ratio");
            auto& t = add<juce::Slider> ({ bx[i] - 58, 537, 116, 24 }, juce::Slider::LinearBar, juce::Slider::NoTextBox);
            t.setTooltip ("Threshold (arrastra)"); t.setColour (juce::Slider::trackColourId, col::violetDim.withAlpha (0.55f));
            sliderAtts.add (new APVTS::SliderAttachment (s, id + "_thresh", t));
            if (i != 1) r.slider.getProperties().set ("accent", (juce::int64) col::cyan.getARGB());
        }
        // Saturador, exciter
        knob ("sat_drive", "Drive", { 1005, 438, 110, 140 }, U ("Cantidad de saturación"));
        add<Choice> ({ 1160, 487, 108, 32 }, s, "sat_mode", U ("Carácter de la saturación"));
        knob ("exc_mix", "Mix", { 1354, 438, 110, 140 }, U ("Mezcla del brillo"));
        add<Choice> ({ 1505, 487, 107, 32 }, s, "exc_color", U ("Zona de frecuencias a excitar"));
        // Flanger, distortion
        knob ("flg_rate", "Rate", { 71, 636, 80, 108 }, U ("Velocidad"));
        knob ("flg_depth", "Depth", { 203, 636, 80, 108 }, U ("Profundidad"));
        knob ("flg_feedback", "Feedback", { 321, 636, 80, 108 }, U ("Realimentación"));
        knob ("dist_drive", "Drive", { 560, 634, 90, 112 }, U ("Cantidad de distorsión"));
        add<Choice> ({ 722, 675, 121, 32 }, s, "dist_mode", U ("Tipo de distorsión"));
        // Filter gate
        add<Choice> ({ 997, 669, 100, 32 }, s, "fgate_time", U ("Duración de cada paso"));
        add<Choice> ({ 1150, 669, 100, 32 }, s, "fgate_filter", U ("Filtro que se mueve con el patrón"));
        knob ("fgate_thresh", "Threshold", { 1278, 640, 82, 106 }, U ("El efecto actúa sobre señal por encima de este nivel"));
        knob ("fgate_depth", "Depth", { 1388, 640, 82, 106 }, U ("Atenuación en los pasos apagados"));
        place (steps, { 1505, 644, 128, 93 });
        // Reverb, delay
        knob ("rev_mix", "Mix", { 70, 802, 80, 108 }, U ("Cantidad de reverb"));
        knob ("rev_decay", "Decay", { 193, 802, 80, 108 }, U ("Duración de la cola"));
        knob ("rev_tone", "Tone", { 316, 802, 80, 108 }, U ("Brillo de la cola"));
        add<Choice> ({ 440, 814, 171, 31 }, s, "rev_type", U ("Tipo de espacio"));
        knob ("dly_mix", "Mix", { 697, 802, 80, 108 }, U ("Cantidad de delay"));
        add<Choice> ({ 804, 835, 80, 31 }, s, "dly_time", U ("Figura rítmica (en modo Sync)"));
        knob ("dly_feedback", "Feedback", { 909, 802, 80, 108 }, U ("Repeticiones"));
        add<Choice> ({ 1031, 814, 162, 31 }, s, "dly_sync", U ("Sincronizado al DAW o tiempo libre en ms"));
        add<Toggle> ({ 1031, 862, 162, 32 }, s, "dly_pingpong", "Ping Pong", U ("Repeticiones alternadas izquierda/derecha"));

        for (auto* c : getChildren())
            c->setBounds (c->getBounds() + moveFor (c->getBounds().getCentre()));
        setSize (designW, designH);
        timerCallback();
        startTimerHz (30);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::bg);
        for (auto& m : moves)
        {
            juce::Graphics::ScopedSaveState state (g);
            g.addTransform (juce::AffineTransform::translation ((float) m.by.x, (float) m.by.y));
            g.reduceClipRegion (m.from.expanded (4));
            paintModules (g);
        }
    }

    void paintModules (juce::Graphics& g)
    {
        g.setGradientFill ({ juce::Colour (0xff24143d), designW * 0.5f, 0.f, col::bg, designW * 0.5f, designH * 0.65f, true });
        g.fillAll();
        const juce::Rectangle<int> panels[] { {19,15,1633,83}, {19,110,320,260}, {349,110,350,260}, {709,110,360,260}, {1079,110,573,261},
            {19,380,394,198}, {424,380,534,198}, {969,380,337,198}, {1317,381,335,198}, {19,589,438,157}, {469,589,465,157}, {945,590,707,157},
            {19,757,623,162}, {653,757,576,162}, {1240,757,412,162} };
        for (auto r : panels)
        {
            juce::Path shape; shape.addRoundedRectangle (r.toFloat(), 14.f);
            juce::DropShadow (juce::Colours::black.withAlpha (0.8f), 18, { 0, 8 }).drawForPath (g, shape);
            g.setGradientFill ({ col::panel.brighter (0.12f), 0, (float) r.getY(), col::panel.darker (0.25f), 0, (float) r.getBottom(), false });
            g.fillPath (shape);
            g.setColour (col::edge); g.strokePath (shape, juce::PathStrokeType (1.2f));
        }
        auto title = [&] (const char* t, int x, int y)
        {
            g.setColour (col::violet); g.fillRoundedRectangle ((float) x - 27, (float) y - 11, 5, 22, 2.5f);
            g.setColour (col::text); g.setFont (juce::FontOptions (18.f, juce::Font::bold));
            g.drawText (t, x - 8, y - 12, 220, 24, juce::Justification::centredLeft);
        };
        title ("MIC GAIN", 79, 134); title ("GATE", 409, 134); title ("VOX-TUNE", 770, 134); title ("EQ VOCAL", 1150, 134);
        title ("DE-ESSER", 85, 405); title ("MULTIBAND COMP", 494, 404); title ("SATURATOR", 1031, 405); title ("EXCITER", 1376, 405);
        title ("FLANGER", 85, 614); title ("DISTORTION", 535, 614); title ("FILTER GATE", 1010, 614);
        title ("REVERB", 85, 781); title ("DELAY", 720, 781);

        auto logo = [&] (int cx, int cy, float big)
        {
            const auto img = juce::ImageCache::getFromMemory (BinaryData::logo_prx_png, BinaryData::logo_prx_pngSize);
            g.drawImage (img, juce::Rectangle<float> ((float) cx - big * 1.6f, (float) cy - big, big * 3.2f, big),
                         juce::RectanglePlacement::centred);
            drawText (g, "VOCAL TOOLKIT", cx, cy + 10, big * 0.33f);
        };
        logo (136, 66, 48.f); logo (1450, 850, 56.f);
        g.setColour (col::violet);
        for (int i = 0; i < 22; ++i)
        {
            const float h = 8 + 60 * std::abs (std::sin ((float) i * 1.7f)) * (float) (i + 3) / 25.f;
            g.fillRect (1252.f + (float) i * 4.6f, 838 - h / 2, 2.f, h);
            g.fillRect (1640.f - (float) i * 4.6f, 838 - h / 2, 2.f, h);
        }

        g.setColour (col::dim); g.setFont (juce::FontOptions (12.f, juce::Font::bold));
        g.drawText ("PRESETS", 412, 25, 80, 14, juce::Justification::centredLeft);

        // Analizador de espectro
        for (int i = 0; i < 48; ++i)
        {
            const float h = 2 + bars[(size_t) i] * 54;
            g.setColour (col::violet.withAlpha (0.55f + 0.45f * bars[(size_t) i]));
            g.fillRect (1062.f + (float) i * 7.8f, 84 - h, 5.f, h);
        }

        // Medidor de entrada: segmentos de 0 a -24 dB
        const float level = proc.mic.levelDb.load();
        for (int i = 0; i < 16; ++i)
        {
            const float db = -24.f + 1.6f * (float) i;
            const auto c = db > -6 ? juce::Colour (0xffff4d5e) : db > -13 ? juce::Colour (0xffffd93d) : juce::Colour (0xff35e06b);
            g.setColour (level >= db ? c : c.withAlpha (0.13f));
            g.fillRect (232, 292 - i * 8, 24, 6);
        }
        g.setColour (col::violet.withAlpha (0.8f));       // zona del punto dulce
        g.fillRect (226, int (175 + 14.f / 24.f * 122) - 9, 3, 11);
        for (int db = 0; db >= -24; db -= 6)
            drawText (g, juce::String (db), 280, 175 + (-db) * 122 / 24, 12.f);
        const bool sweet = level >= -14.f && level <= -12.f, clip = proc.mic.clip.load();
        g.setColour (col::field); g.fillRoundedRectangle (58, 323, 240, 32, 8);
        g.setColour (clip ? juce::Colour (0xffff4d5e) : sweet ? juce::Colour (0xff35e06b) : col::edge);
        g.drawRoundedRectangle (58, 323, 240, 32, 8, 1.4f);
        g.fillEllipse (68, 331, 16, 16);
        drawText (g, clip ? U ("CLIP (clic para borrar)") : U (sweet ? "PUNTO DULCE ✓" : "Punto Dulce:  -14 / -12 dB"), 187, 339, 14.f);

        auto gr = [&] (juce::Rectangle<int> r, float db, float range)
        {
            g.setColour (col::field); g.fillRect (r);
            g.setColour (col::violet); g.fillRect (r.withHeight (int ((float) r.getHeight() * juce::jlimit (0.f, 1.f, db / range))));
            g.setColour (col::edge); g.drawRect (r);
        };
        gr ({ 337, 438, 18, 100 }, proc.deesser.meter.load(), 12.f);
        for (int db : { 0, 6, 12 }) drawText (g, juce::String (-db), 376, 446 + db * 7, 12.f);
        drawText (g, "GR", 346, 556, 13.f);
        gr ({ 688, 185, 6, 130 }, proc.gate.meter.load(), 60.f);
        const float hz = proc.tune.detectedHz.load();
        if (hz > 0)
        {
            const int midi = juce::roundToInt (69 + 12 * std::log2 (hz / 440.f));
            drawText (g, juce::MidiMessage::getMidiNoteName (midi, true, true, 4) + "  " + juce::String (juce::roundToInt (hz)) + " Hz", 975, 350, 13.f, col::violet);
        }

        const juce::String bn[] { "Low", "Mid", "High" };
        for (int i = 0; i < 3; ++i)
        {
            const int x = 527 + i * 156;
            drawText (g, bn[i], x, 430, 15.f, i == 1 ? col::violet : col::cyan);
            drawText (g, "Ratio", x, 527, 12.f, col::text, false);
            gr ({ x + 50, 446, 5, 60 }, proc.comp.band[i].gr.load(), 18.f);
        }

        drawText (g, "Mode", 1182, 472, 15.f); drawText (g, "Color", 1527, 472, 15.f); drawText (g, "Mode", 742, 661, 15.f);
        drawText (g, "Time", 1017, 657, 14.f); drawText (g, "Filter", 1172, 657, 14.f);
        drawText (g, "Type", 458, 806, 13.f); drawText (g, "Mode", 1050, 806, 13.f); drawText (g, "Time", 844, 823, 14.f);
        g.setColour (col::violetDim.withAlpha (0.5f));
        for (int i = 0; i < 6; ++i) g.drawRect (440.f + (float) i * 13, 856.f + (float) i * 4, 171.f - (float) i * 26, 48.f - (float) i * 8, 1.f);
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        for (auto& m : moves)
        {
            juce::Graphics::ScopedSaveState state (g);
            g.addTransform (juce::AffineTransform::translation ((float) m.by.x, (float) m.by.y));
            g.reduceClipRegion (m.from);
            paintLabels (g);
        }
    }

    void paintLabels (juce::Graphics& g)
    {
        const float y0 = 156;
        for (auto [t, y] : { std::pair { "+12", 0.147f }, std::pair { "0", 0.5f }, std::pair { "-12", 0.853f } })
            drawText (g, t, 1118, int (y0 + 117 * y), 13.f);
        const char* n[] { "HPF", "Low", "Mid High", "LPF" };
        const int x[] { 1192, 1319, 1452, 1580 };
        for (int i = 0; i < 4; ++i) drawText (g, n[i], x[i], 285, 13.f);
        const char* bands[] { "low", "mid", "high" };
        for (int i = 0; i < 3; ++i)
        {
            const auto* v = proc.apvts.getRawParameterValue ("comp_" + juce::String (bands[i]) + "_thresh");
            drawText (g, "Thresh  " + juce::String (v->load(), 1) + " dB", 527 + i * 156, 549, 12.f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (juce::Rectangle<int> (58, 160, 260, 200).contains (e.getPosition())) proc.mic.clip = false;
    }

private:
    juce::Rectangle<int> getEditorArea (juce::Rectangle<int> r) const { return getParentComponent()->getLocalArea (this, r + moveFor (r.getCentre())); }

    template <typename C, typename... Args> C& add (juce::Rectangle<int> r, Args&&... args)
    {
        auto* c = new C (std::forward<Args> (args)...);
        owned.add (c); place (*c, r); return *c;
    }
    void place (juce::Component& c, juce::Rectangle<int> r) { addAndMakeVisible (c); c.setBounds (r); }
    Knob& knob (const juce::String& id, const juce::String& cap, juce::Rectangle<int> r, const juce::String& tip)
    {
        return add<Knob> (r, proc.apvts, id, cap, tip);
    }
    void button (const juce::String& t, juce::Rectangle<int> r, const juce::String& tip, std::function<void()> fn)
    {
        auto& b = add<juce::TextButton> (r, t);
        b.setTooltip (tip); b.onClick = std::move (fn);
    }
    void stepPreset (int delta)
    {
        const int n = (int) factoryPresets().size();
        const int now = juce::jmax (0, presets.getSelectedId() - 1);
        presets.setSelectedId ((now + delta + n) % n + 1);
    }
    void choose (bool saving)
    {
        const auto folder = Processor::userPresetFolder();
        folder.createDirectory();
        chooser = std::make_unique<juce::FileChooser> (saving ? "Guardar preset" : "Cargar preset", folder, "*.prxpreset");
        const int flags = juce::FileBrowserComponent::canSelectFiles
            | (saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting : juce::FileBrowserComponent::openMode);
        chooser->launchAsync (flags, [this, saving] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f == juce::File()) return;
            const bool ok = saving ? proc.savePreset (f.withFileExtension ("prxpreset")) : proc.loadPreset (f);
            if (! ok)
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "PRX",
                    saving ? "No se pudo guardar el preset." : U ("Ese archivo no es un preset válido de PRX."));
        });
    }
    void timerCallback() override
    {
        fft();
        const auto name = proc.presetName();
        if (name != shownName)
        {
            shownName = name;
            int id = 0;
            for (int i = 0; i < presets.getNumItems(); ++i) if (presets.getItemText (i) == name) id = i + 1;
            presets.setSelectedId (id, juce::dontSendNotification);
            if (id == 0) presets.setText (name, juce::dontSendNotification);
        }
        repaint();
    }
    void fft()
    {
        std::array<float, Processor::scopeSize * 2> d {};
        const int pos = proc.scopePos.load();
        for (int i = 0; i < Processor::scopeSize; ++i) d[(size_t) i] = proc.scope[(size_t) ((pos + i) % Processor::scopeSize)].load();
        window.multiplyWithWindowingTable (d.data(), Processor::scopeSize);
        transform.performFrequencyOnlyForwardTransform (d.data());
        for (int i = 0; i < 48; ++i)
        {
            const int lo = (int) std::pow (1000.0, i / 48.0), hi = juce::jmax (lo + 1, (int) std::pow (1000.0, (i + 1) / 48.0));
            float m = 0; for (int k = lo; k < hi; ++k) m = juce::jmax (m, d[(size_t) k]);
            const float v = juce::jlimit (0.f, 1.f, (gainToDb (m / (Processor::scopeSize / 4.f)) + 70.f) / 70.f);
            bars[(size_t) i] = juce::jmax (v, bars[(size_t) i] * 0.82f);
        }
    }

    Processor& proc;
    EqGraph graph;
    StepGrid steps;
    juce::ComboBox presets;
    juce::OwnedArray<juce::Component> owned;
    juce::OwnedArray<APVTS::SliderAttachment> sliderAtts;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String shownName;
    juce::dsp::FFT transform { 11 };
    juce::dsp::WindowingFunction<float> window { (size_t) Processor::scopeSize, juce::dsp::WindowingFunction<float>::hann };
    std::array<float, 48> bars {};
};

Editor::Editor (Processor& p) : AudioProcessorEditor (p), look (std::make_unique<Look>())
{
    setLookAndFeel (look.get());
    rack = std::make_unique<Rack> (p);
    addAndMakeVisible (*rack);
    setResizable (true, true);
    setResizeLimits (900, 506, 2508, 1412);
    getConstrainer()->setFixedAspectRatio ((double) designW / designH);
    setSize (1100, juce::roundToInt (1100.0 * designH / designW));
}

Editor::~Editor() { rack.reset(); setLookAndFeel (nullptr); }

void Editor::resized()
{
    if (rack) rack->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) designW));
}
} // namespace prx
