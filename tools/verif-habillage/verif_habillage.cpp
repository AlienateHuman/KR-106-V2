// Verification de l'habillage (criteres 3, 4 et 6 du plan) et de la copie de banque.
// Usage : verif_habillage <dossier de sortie> <banque .csv exterieure au dossier KR106-V2> [partie]
//   images : une image par etat (tout a 0, au milieu, au maximum, eteint, enfonce), facade et taille,
//            a comparer a la maquette (rendre_maquette.py puis comparer_maquette.py)
//   suivi  : la facade suit le reglage 60/106
//   souris : chaque controle essaye par le vrai chemin souris de JUCE, puis la fenetre visible
//            comparee a un dessin complet.
//   fenetres : chaque menu et fenetre ouvert dans les deux facades, essaye, enregistre en image, et
//            plus aucun pixel de l'ancien vert pur. Sans partie : tout, dans cet ordre, apres la banque.
// Code de sortie 0 si tout passe. Remet settings.json et le dossier KR106-V2 comme avant.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cstdio>
#include <functional>
#include <memory>
#include <thread>
#include <vector>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#undef near
#undef far

static int failures = 0;
static void check(bool ok, const juce::String& what)
{
    std::printf("%s ; %s\n", ok ? "OK    " : "ECHEC ", what.toRawUTF8());
    std::fflush(stdout);
    if (!ok) ++failures;
}

// natif = le moteur que l'on voit a l'ecran (Direct2D sous Windows).
static juce::Image snapshot(juce::Component& c, bool native)
{
    juce::Image img = native ? juce::Image(juce::Image::RGB, c.getWidth(), c.getHeight(), true, juce::NativeImageType())
                             : juce::Image(juce::Image::RGB, c.getWidth(), c.getHeight(), true, juce::SoftwareImageType());
    { juce::Graphics g(img); c.paintEntireComponent(g, true); }
    return img;
}

static bool savePng(const juce::Image& img, const juce::File& f)
{
    f.deleteFile();
    juce::FileOutputStream os(f);
    return os.openedOk() && juce::PNGImageFormat().writeImageToStream(img, os);
}

// Facade affichee, lue dans l'image : bandeau DCO orange (60) ou rouge (106), en (330, 10).
static bool looks106(juce::Component& ed)
{
    const float s = ed.getWidth() / 940.f;
    juce::Image dot(juce::Image::RGB, 1, 1, true, juce::SoftwareImageType());
    juce::Graphics g(dot);
    g.addTransform(juce::AffineTransform::translation(-std::floor(330 * s), -std::floor(10 * s)));
    ed.paintEntireComponent(g, true);
    return dot.getPixelAt(0, 0).getGreen() < 45;
}

// Enchaine des changements et chronometre la facade avec la vraie boucle de messages.
struct Follow : juce::Timer
{
    struct Step { juce::String name; std::function<bool()> act; }; // act rend la facade attendue (vrai = 106)
    KR106Editor& ed; std::vector<Step> steps; size_t at = 0; bool waiting = false, expected = false; double t0 = 0, settle = 0;
    Follow(KR106Editor& e, std::vector<Step> s) : ed(e), steps(std::move(s)) { startTimer(5); }
    void timerCallback() override
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (now < settle) return;
        if (!waiting)
        {
            if (at == steps.size()) { stopTimer(); juce::MessageManager::getInstance()->stopDispatchLoop(); return; }
            t0 = now; expected = steps[at].act(); waiting = true; return;
        }
        const bool reached = looks106(ed) == expected;
        const double took = juce::Time::getMillisecondCounterHiRes() - t0; // apres le dessin : la mise a la taille compte
        if (!reached && took < 2000) return;
        check(reached && took < 500, "facade " + juce::String(expected ? "106" : "60 ") + " apres " + steps[at].name
              + " : " + (reached ? juce::String(took, 1) + " ms" : juce::String("jamais")));
        ++at; waiting = false; settle = now + 300 + juce::Random::getSystemRandom().nextInt(250); // instant au hasard dans le cycle de la minuterie
    }
};

// Laisse tourner la boucle de messages de Windows (minuterie, dessin de la fenetre).
static void pump(int ms)
{
    for (const auto end = juce::Time::getMillisecondCounterHiRes() + ms; juce::Time::getMillisecondCounterHiRes() < end;)
    {
        for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);) { TranslateMessage(&m); DispatchMessageW(&m); }
        Sleep(1);
    }
}

// Ce que montre vraiment la fenetre (assemblage des dessins partiels).
static juce::Image windowImage(juce::Component& c)
{
    auto* hwnd = static_cast<HWND>(c.getPeer()->getNativeHandle());
    const int w = c.getWidth(), h = c.getHeight();
    HDC screen = GetDC(nullptr), dc = CreateCompatibleDC(screen);
    BITMAPINFO bi = {};
    bi.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    auto old = SelectObject(dc, bmp);
    PrintWindow(hwnd, dc, 2 /* PW_RENDERFULLCONTENT */);
    GdiFlush();
    juce::Image img(juce::Image::RGB, w, h, true, juce::SoftwareImageType());
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const auto* px = static_cast<const juce::uint8*>(bits) + (y * w + x) * 4;
            img.setPixelAt(x, y, juce::Colour(px[2], px[1], px[0]));
        }
    SelectObject(dc, old); DeleteObject(bmp); DeleteDC(dc); ReleaseDC(nullptr, screen);
    return img;
}

// Souris simulee : passe par la fenetre, donc par la vraie recherche du controle sous le pointeur.
// Positions en pixels de base (940 x 224).
struct Mouse
{
    juce::Component& ed; float s; juce::Point<float> at; juce::int64 t = juce::Time::currentTimeMillis();
    void send(juce::ModifierKeys mods)
    {
        t += 20;
        ed.getPeer()->handleMouseEvent(juce::MouseInputSource::InputSourceType::mouse, at * s, mods,
                                       juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, t);
    }
    void move(float x, float y) { at = { x, y }; send({}); }
    void down(int button = juce::ModifierKeys::leftButtonModifier) { send(button); }
    void drag(float dx, float dy) // en petits pas, comme une vraie main
    {
        const auto from = at;
        for (int i = 1; i <= 8; ++i) { at = from + juce::Point<float>(dx, dy) * (i / 8.f); send(juce::ModifierKeys::leftButtonModifier); }
    }
    void up() { send({}); }
    void click(float x, float y, int button = juce::ModifierKeys::leftButtonModifier) { move(x, y); down(button); up(); t += 1000; }
    void wheel(float x, float y, float dy)
    {
        move(x, y); t += 20;
        juce::MouseWheelDetails d {}; d.deltaY = dy;
        ed.getPeer()->handleMouseWheel(juce::MouseInputSource::InputSourceType::mouse, at * s, t, d);
    }
};

static void testMouse(KR106AudioProcessor& proc, const juce::File& out)
{
    POINT realCursor; GetCursorPos(&realCursor); // les curseurs replacent le vrai pointeur au relachement : on le remettra
    const float scale = 2.f;
    proc.mUIScale = scale;
    proc.setRateAndBufferSizeDetails(48000.0, 512); proc.prepareToPlay(48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setAlwaysOnTop(true); // JUCE ignore un clic la ou une autre fenetre recouvre la sienne (WindowFromPoint)
    ed->setTopLeftPosition(0, 0);
    ed->setVisible(true);
    ed->addToDesktop(juce::ComponentPeer::windowIsTemporary);
    pump(300);
    auto& content = *ed->getChildComponent(0);
    Mouse m { *ed, scale, {} };
    auto get = [&](int i) { return proc.getParam(i)->getValue(); };
    auto set = [&](int i, float v) { proc.getParam(i)->setValueNotifyingHost(v); };
    auto near = [](float a, float b) { return std::abs(a - b) < 0.011f; };
    juce::AudioBuffer<float> audio(2, 512);
    auto run = [&](int blocks, std::vector<juce::MidiMessage> midi = {}) // fait avancer le moteur ; rend le niveau
    {
        float peak = 0.f;
        for (int i = 0; i < blocks; ++i)
        {
            juce::MidiBuffer mb; if (i == 0) for (auto& e : midi) mb.addEvent(e, 0);
            audio.clear(); proc.processBlock(audio, mb); peak = juce::jmax(peak, audio.getMagnitude(0, 512));
        }
        return peak;
    };
    // L'essai ne doit changer QUE le reglage vise
    std::vector<float> before(kNumParams);
    auto remember = [&] { for (int i = 0; i < kNumParams; ++i) before[static_cast<size_t>(i)] = get(i); };
    auto others = [&](std::initializer_list<int> except)
    {
        for (int i = 0; i < kNumParams; ++i)
            if (std::find(except.begin(), except.end(), i) == except.end() && get(i) != before[static_cast<size_t>(i)]) return false;
        return true;
    };
    auto partial = [&](const juce::String& when) // la fenetre visible = un dessin complet neuf ?
    {
        juce::Image seen, full;
        int bad = 1, worst = 0; juce::Point<int> where;
        {
        pump(250);
        seen = windowImage(*ed); full = snapshot(*ed, true); bad = worst = 0;
        for (int y = 0; y < seen.getHeight(); ++y)
            for (int x = 0; x < seen.getWidth(); ++x)
            {
                const auto a = seen.getPixelAt(x, y), b = full.getPixelAt(x, y);
                const int d = juce::jmax(std::abs(a.getRed() - b.getRed()), std::abs(a.getGreen() - b.getGreen()), std::abs(a.getBlue() - b.getBlue()));
                // A part : le tiret du nom change a chaque dessin (code d'origine), et Direct2D lisse les
                // traits des icones un peu autrement au premier dessin.
                const float bx = x / m.s, by = y / m.s;
                if (juce::Rectangle<float>(908.f, 86.f, 10.f, 14.f).contains(bx, by)) continue;
                const int tolerance = juce::Rectangle<float>(741.f, 75.f, 37.f, 18.f).contains(bx, by) ? 20 : 3;
                if (d > tolerance) { ++bad; if (d > worst) { worst = d; where = { x, y }; } }
            }
        }
        check(bad == 0, "fenetre visible = dessin complet, " + when + " : " + juce::String(bad) + " pixels differents"
              + (bad ? ", pire " + juce::String(worst) + " en " + juce::String(where.x / scale, 1) + "," + juce::String(where.y / scale, 1) : juce::String()));
        if (bad) { savePng(seen, out.getChildFile("fenetre-vue.png")); savePng(full, out.getChildFile("fenetre-attendue.png")); }
    };
    partial("a l'ouverture");

    struct At { int param; float x, y; const char* name; };
    for (const At& c : std::vector<At> { { kBenderDco, 34, 147, "BENDER DCO" }, { kBenderVcf, 52, 147, "BENDER VCF" }, { kBenderLfo, 70, 147, "BENDER LFO" },
             { kArpRate, 227, 33, "ARP RATE" }, { kLfoRate, 249, 33, "LFO RATE" }, { kLfoDelay, 267, 33, "LFO DELAY" }, { kDcoLfo, 313, 33, "DCO LFO" }, { kDcoPwm, 331, 33, "PWM" },
             { kDcoSub, 427, 33, "SUB" }, { kDcoNoise, 445, 33, "NOISE" }, { kHpfFreq, 470, 33, "HPF" }, { kVcfFreq, 495, 33, "VCF FREQ" }, { kVcfRes, 513, 33, "VCF RES" },
             { kVcfEnv, 549, 33, "VCF ENV" }, { kVcfLfo, 567, 33, "VCF LFO" }, { kVcfKbd, 585, 33, "VCF KYBD" }, { kVcaLevel, 634, 33, "VCA LEVEL" },
             { kEnvA, 656, 33, "ATTACK" }, { kEnvD, 674, 33, "DECAY" }, { kEnvS, 692, 33, "SUSTAIN" }, { kEnvR, 710, 33, "RELEASE" } })
    {
        const bool hpf = c.param == kHpfFreq;
        set(c.param, hpf ? 1.f / 3.f : 0.5f); remember();
        const float start = get(c.param);
        m.move(c.x + 9, c.y + 44.5f - start * 40.f); m.down(); m.drag(0, -44); m.up(); m.t += 1000;
        const float raw = start + 44.f / 127.f, want = hpf ? std::round(raw * 3.f) / 3.f : raw, got = get(c.param);
        check(near(got, want) && others({ c.param }), juce::String("glisser ") + c.name + " de 44 px : " + juce::String(start, 3) + " -> " + juce::String(got, 3) + " (attendu " + juce::String(want, 3) + ")");

        // Clic hors de la poignee : le curseur y va (HPF : cran le plus proche). Clic sur la poignee : rien ne bouge.
        juce::String bad;
        auto cran = [&](float v) { return hpf ? std::round(v * 3.f) / 3.f : v; };
        auto at = [&](float v) { return c.y + 44.5f - v * 40.f; };
        for (float from : { 0.f, 1.f / 3.f, 2.f / 3.f, 1.f })
            for (float to : { 0.f, 0.17f, 0.3f, 0.5f, 0.7f, 0.83f, 1.f })
            {
                set(c.param, from); remember(); m.click(c.x + 9, at(to));
                const float v = get(c.param), expected = std::abs(to - from) * 40.f > 5.f ? cran(to) : from;
                if (!near(v, expected) || !others({ c.param })) bad << juce::String(from, 2) << "->" << juce::String(to, 2) << " donne " << juce::String(v, 3) << " ; ";
            }
        set(c.param, 0.f); m.move(c.x + 9, at(0.5f)); m.down(); m.drag(0, -20); m.up(); m.t += 1000;
        if (!near(get(c.param), cran(0.5f + 20.f / 127.f))) bad << "clic puis glisse donne " << juce::String(get(c.param), 3) << " ; ";
        set(c.param, 0.f); m.click(c.x + 9, at(0.f), juce::ModifierKeys::rightButtonModifier); const bool learning = proc.mMidiLearnParam.load() >= 0;
        m.click(c.x + 9, at(1.f));
        if (!learning || proc.mMidiLearnParam.load() >= 0 || !near(get(c.param), 0.f)) bad << "annuler MIDI Learn change la valeur ; ";
        check(bad.isEmpty(), juce::String("cliquer sur la fente de ") + c.name + " (28 clics, clic puis glisse, MIDI Learn) " + bad);
    }
    for (const At& c : std::vector<At> { { kTuning, 40, 64, "TUNE" }, { kMasterVol, 30, 118, "VOLUME" }, { kPortaRate, 66, 118, "PORTAMENTO" } })
    {
        set(c.param, 0.5f); remember();
        m.move(c.x + 11, c.y + 13); m.down(); m.drag(0, -40); m.up(); m.t += 1000;
        const float want = 0.5f + 40.f / (c.param == kTuning ? 205.f : 127.f);
        check(near(get(c.param), want) && others({ c.param }), juce::String("glisser ") + c.name + " de 40 px : " + juce::String(get(c.param), 3) + " (attendu " + juce::String(want, 3) + ")");
    }
    for (const At& c : std::vector<At> { { kTranspose, 95, 43, "TRANSPOSE" }, { kHold, 122, 43, "HOLD" }, { kArpeggio, 154, 43, "ARPEGGIO" }, { kDcoPulse, 377, 43, "PULSE" },
             { kDcoSaw, 393, 43, "SAW" }, { kDcoSubSw, 409, 43, "SUB" }, { kChorusI, 751, 43, "CHORUS I" }, { kChorusII, 767, 43, "CHORUS II" }, { kPower, 46, 40, "POWER" } })
    {
        remember(); const float a = get(c.param);
        m.click(c.x + 8, c.y + 12); const float b = get(c.param); const bool alone = others({ c.param });
        m.click(c.x + 8, c.y + 12); const float d = get(c.param);
        check(a != b && a == d && alone, juce::String("cliquer ") + c.name + " deux fois : " + juce::String(a, 0) + " -> " + juce::String(b, 0) + " -> " + juce::String(d, 0));
    }
    set(kChorusI, 1.f); set(kChorusII, 1.f); remember(); m.click(743, 60);
    check(get(kChorusI) == 0.f && get(kChorusII) == 0.f && others({ kChorusI, kChorusII }), "cliquer CHORUS OFF eteint I et II");
    struct Lever { int param; float x, y; int n; bool horizontal; const char* name; };
    for (const Lever& l : std::vector<Lever> { { kPortaMode, 92, 161, 3, false, "PORTAMENTO" }, { kArpMode, 175, 46, 3, false, "ARP MODE" }, { kArpRange, 210, 46, 3, false, "ARP RANGE" },
             { kLfoMode, 294, 46, 2, false, "LFO TRIG" }, { kPwmMode, 351, 46, 3, false, "PWM" }, { kVcfEnvInv, 536, 46, 2, false, "VCF ENV" }, { kVcaMode, 614, 45, 2, false, "VCA" },
             { kOctTranspose, 389, 84, 3, true, "OCTAVE" }, { kAdsrMode, 680, 84, 2, true, "60/106" } })
    {
        const float x = l.x + (l.horizontal ? 12.f : 4.f), y = l.y + (l.horizontal ? 4.f : 12.f), last = static_cast<float>(l.n - 1);
        set(l.param, 0.f); remember();
        bool ok = true;
        for (int i = 1; i <= l.n; ++i) { m.click(x, y); ok = ok && near(get(l.param), (i % l.n) / last); }
        auto pull = [&](float d) { set(l.param, 0.f); m.move(x, y); m.down(); m.drag(l.horizontal ? d : 0.f, l.horizontal ? 0.f : d); m.up(); m.t += 1000; return get(l.param); };
        ok = ok && near(pull(11.f), 0.f) && near(pull(13.f), 1.f / last) && near(pull(25.f), juce::jmin(1.f, 2.f / last)) && others({ l.param });
        check(ok, juce::String("levier ") + l.name + " : clics en boucle, et un cran tous les 12 px en glissant");
    }
    set(kAdsrMode, 1.f);
    partial("apres tous les clics et glissements");

    // Bender : hauteur, declenchement du LFO vers le haut, retour au centre
    m.move(96, 208); m.down(); m.drag(40, 0); const float bent = get(kBender);
    m.drag(0, -6);
    auto modWheel = [&] // derniere valeur de la molette de modulation sortie du moteur, -1 si aucune
    {
        int value = -1; juce::MidiBuffer mb; audio.clear(); proc.processBlock(audio, mb);
        for (const auto e : mb) if (e.getMessage().isControllerOfType(1)) value = e.getMessage().getControllerValue();
        return value;
    };
    const int pushed = modWheel(); pump(150);
    savePng(snapshot(*ed, true), out.getChildFile("bender-pousse.png"));
    m.up(); m.t += 1000; const int back = modWheel();
    check(near(bent, 0.5f + 40.f / 256.f) && pushed == 127 && back == 0 && get(kBender) == 0.5f, "bender : glisser, pousser vers le haut (LFO), relacher au centre");

    // Double-clic : saisie d'une valeur
    set(kVcfFreq, 0.5f); const int children = content.getNumChildComponents();
    m.move(504, 57); m.down(); m.up(); m.down(); m.up(); m.t += 1000;
    juce::TextEditor* box = nullptr;
    for (auto* ch : content.getChildren()) if (auto* te = dynamic_cast<juce::TextEditor*>(ch)) box = te;
    check(box != nullptr, "double-clic sur VCF FREQ ouvre la saisie");
    if (box != nullptr) { box->setText(proc.getParam(kVcfFreq)->getText(0.25f, 64), false); box->onReturnKey(); }
    check(std::abs(get(kVcfFreq) - 0.25f) < 0.02f && content.getNumChildComponents() == children, "la valeur tapee est prise : " + juce::String(get(kVcfFreq), 3));

    // MIDI Learn : clic droit, puis un controleur MIDI
    set(kVcfFreq, 0.5f); run(2, { juce::MidiMessage::controllerEvent(1, 20, 127) });
    check(std::abs(get(kVcfFreq) - 0.5f) < 0.01f, "avant MIDI Learn, le controleur 20 ne fait rien");
    m.click(504, 57, juce::ModifierKeys::rightButtonModifier);
    const bool waiting = proc.mMidiLearnParam.load() == kVcfFreq; partial("MIDI Learn en attente");
    savePng(snapshot(*ed, true), out.getChildFile("midi-learn.png"));
    // Le 20 n'est lie a rien au depart (le 74 pilote deja VCF FREQ : l'apprendre ne prouverait rien)
    run(2, { juce::MidiMessage::controllerEvent(1, 20, 10) }); run(2, { juce::MidiMessage::controllerEvent(1, 20, 127) });
    const float learned = get(kVcfFreq); run(2, { juce::MidiMessage::controllerEvent(1, 20, 0) });
    check(waiting && proc.getCCForParam(kVcfFreq) == 20 && learned > 0.99f && get(kVcfFreq) < 0.01f && proc.mMidiLearnParam.load() < 0, "clic droit : MIDI Learn, le controleur 20 pilote VCF FREQ");

    // Touches : note, Hold, transposition, arpegiateur
    auto silence = [&] { proc.setCurrentProgram(0); set(kMasterVol, 0.7f); set(kVcaLevel, 0.7f); set(kArpeggio, 0.f); set(kTranspose, 0.f); set(kHold, 0.f); run(150); };
    silence();
    m.move(129 + 7 * 22 + 6, 205); m.down(); const float loud = run(40); const bool held = proc.mKeyboardHeld.test(48); partial("touche enfoncee");
    // En vrai le moteur tourne sans arret. Ici il attend : si l'ecran se met a jour entre le relachement et run(),
    // il rallume la touche a tort et le clic suivant la coupe au lieu de la jouer. pump() laisse l'ecran se recaler.
    auto settle = [&] { run(4); pump(80); };
    m.up(); m.t += 1000; settle(); const bool released = !proc.mKeyboardHeld.test(48);
    check(held && released && loud > 0.001f, "touche do 3 : jouee, relachee, son " + juce::String(loud, 3));
    m.move(129 + 154 + 20, 130); m.down(); run(4); const bool black = proc.mKeyboardHeld.test(49); m.up(); m.t += 1000; settle();
    check(black, "touche noire do diese 3");
    set(kHold, 1.f); run(2); m.click(129 + 7 * 22 + 6, 205); run(4); const bool kept = proc.mKeyboardHeld.test(48); m.click(129 + 7 * 22 + 6, 205); run(4);
    check(kept && !proc.mKeyboardHeld.test(48), "HOLD : la note reste, un deuxieme clic la coupe");
    set(kHold, 0.f); set(kTranspose, 1.f); m.click(129 + 16 * 22 + 6, 205); // mi 4 = +4 demi-tons
    const int offset = juce::roundToInt(proc.getParam(kTransposeOffset)->convertFrom0to1(get(kTransposeOffset)));
    partial("transposition affichee"); savePng(snapshot(*ed, true), out.getChildFile("transposition.png"));
    check(offset == 4, "TRANSPOSE : clic sur mi 4 = +" + juce::String(offset) + " demi-tons");
    m.click(129 + 14 * 22 + 6, 205); silence(); settle();
    check(get(kTransposeOffset) == proc.getParam(kTransposeOffset)->convertTo0to1(0.f), "TRANSPOSE : clic sur do 4 = retour a 0");
    set(kArpRate, 0.2f); set(kArpeggio, 1.f); set(kHold, 1.f); run(2);
    m.click(129 + 7 * 22 + 6, 205); m.click(129 + 9 * 22 + 6, 205);
    int steps = 0; { float last = 0.f, top = 0.02f; bool low = true; set(kEnvS, 0.f); set(kEnvD, 0.1f); set(kEnvR, 0.f); set(kEnvA, 0.f); set(kVcaMode, 0.f); run(20);
        for (int i = 0; i < 190; ++i) { last = run(1); top = juce::jmax(top, last); if (low && last > top * 0.5f) { ++steps; low = false; } else if (last < top * 0.2f) low = true; } }
    savePng(snapshot(*ed, true), out.getChildFile("arpege.png"));
    std::printf("INFO   ; arpegiateur : %d attaques nettes en 2 s (deux touches tenues)\n", steps);
    check(proc.mKeyboardHeld.test(48) && proc.mKeyboardHeld.test(52), "ARPEGGIO + HOLD : les deux touches restent tenues");
    silence(); proc.forceReleaseNote(48); proc.forceReleaseNote(52); run(4);

    // Ecran, nom du son, icones
    const int page = proc.mScopePage; m.click(913, 76);
    check(proc.mScopePage != page, "fleche de l'ecran : page " + juce::String(page) + " -> " + juce::String(proc.mScopePage)); m.click(795, 76);
    check(proc.mScopePage == page, "fleche gauche : retour");
    const int prog = proc.getCurrentProgram(); m.wheel(850, 93, 1.f); const int next = proc.getCurrentProgram(); m.wheel(850, 93, -1.f);
    check(next == prog + 1 && proc.getCurrentProgram() == prog, "molette sur le nom : son suivant, puis precedent");
    m.click(850, 93); check(content.getNumChildComponents() == children + 1, "clic sur le nom : liste des sons ouverte");
    if (auto* sheet = content.getChildComponent(content.getNumChildComponents() - 1)) sheet->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)); pump(100);
    check(content.getNumChildComponents() == children, "Echap ferme la liste");
    m.click(750, 84); check(content.getNumChildComponents() == children + 1, "icone engrenage : menu ouvert");
    if (auto* sheet = content.getChildComponent(content.getNumChildComponents() - 1)) sheet->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)); pump(100);
    check(content.getNumChildComponents() == children, "Echap ferme le menu");

    // Restes de dessin : infobulle sur le controle puis partie, POWER eteint, etirement libre
    m.move(504, 57); pump(300); m.move(480, 100); partial("apres le depart d'une infobulle");
    set(kDcoPulse, 1.f); set(kDcoSaw, 1.f); set(kChorusI, 1.f); set(kHold, 1.f); partial("temoins allumes");
    for (int i = 1; i <= 5; ++i) // chaque page de l'ecran, avec un accord tenu
    {
        run(2, { juce::MidiMessage::noteOn(1, 48, 1.f), juce::MidiMessage::noteOn(1, 55, 1.f) }); run(8); m.click(913, 76); m.move(480, 100); for (int j = 0; j < 12; ++j) { run(3); pump(35); }
        savePng(snapshot(*ed, true), out.getChildFile("ecran-" + juce::String(proc.mScopePage) + ".png"));
    }
    m.click(913, 76); run(2, { juce::MidiMessage::noteOff(1, 48), juce::MidiMessage::noteOff(1, 55) });
    m.click(53, 49); check(get(kPower) == 0.f, "POWER eteint"); partial("eteint");
    KR106PresetDisplay* nameBox = nullptr;
    for (auto* ch : content.getChildren())
        if (auto* d = dynamic_cast<KR106PresetDisplay*>(ch)) nameBox = d;
    const auto onName = nameBox != nullptr ? nameBox->getBounds().getCentre().toFloat() : juce::Point<float>();
    const int program = proc.getCurrentProgram();
    m.wheel(onName.x, onName.y, 0.1f); m.wheel(onName.x, onName.y, -0.1f); m.wheel(onName.x, onName.y, -0.1f); pump(100);
    check(nameBox != nullptr && proc.getCurrentProgram() == program, "POWER eteint : la molette sur le nom cache ne change pas le son");
    m.click(53, 49); pump(100); m.wheel(onName.x, onName.y, 0.1f); pump(100);
    check(proc.getCurrentProgram() != program, "allume : la molette sur le nom change le son (contre-epreuve)");
    m.wheel(onName.x, onName.y, -0.1f); pump(100); m.click(53, 49); check(get(kPower) == 0.f, "POWER eteint de nouveau");
    m.move(385, 60); pump(300); m.move(480, 100); m.click(385, 62); m.move(504, 57); pump(300); m.move(480, 100); partial("eteint, apres infobulles et clic");
    m.move(504, 57); m.down(); m.drag(0, 30); m.up(); m.t += 1000; m.move(480, 100); partial("eteint, apres glissement");
    m.click(53, 49); pump(300); partial("rallume");
    double slowest = 0.0; // etirer la fenetre a la main : chaque taille doit se dessiner vite
    for (int w = 1100; w < 2700; w += 97)
    {
        ed->setSize(w, juce::roundToInt(w * 224 / 940.0));
        const double start = juce::Time::getMillisecondCounterHiRes(); snapshot(*ed, true); slowest = juce::jmax(slowest, juce::Time::getMillisecondCounterHiRes() - start);
    }
    check(slowest < 33.0, "etirement : dessin le plus lent " + juce::String(slowest, 1) + " ms, lecture de l'image comprise");
    ed->setSize(1371, juce::roundToInt(1371 * 224 / 940.0)); m.s = 1371 / 940.f; pump(200); partial("fenetre etiree a 146 %");
    { // apres l'etirement, aussi nette qu'une fenetre ouverte directement a cette taille ?
        std::unique_ptr<juce::AudioProcessorEditor> fresh(proc.createEditor());
        fresh->setSize(ed->getWidth(), ed->getHeight());
        pump(300); // la fenetre neuve lit les touches tenues, et devient nette a son tour
        const auto a = snapshot(*ed, false), b = snapshot(*fresh, false);
        savePng(a, out.getChildFile("apres-etirement.png")); savePng(b, out.getChildFile("fenetre-neuve.png"));
        int differences = 0;
        const auto still = juce::Rectangle<int>(0, 0, 741, 224); // sans l'ecran, qui bouge
        for (int y = 0; y < a.getHeight(); ++y)
            for (int x = 0; x < a.getWidth(); ++x)
                if (still.contains(static_cast<int>(x / m.s), static_cast<int>(y / m.s)))
                {
                    const auto p = a.getPixelAt(x, y), q = b.getPixelAt(x, y);
                    if (juce::jmax(std::abs(p.getRed() - q.getRed()), std::abs(p.getGreen() - q.getGreen()), std::abs(p.getBlue() - q.getBlue())) > 3) ++differences;
                }
        check(differences == 0, "apres l'etirement = fenetre neuve de meme taille : " + juce::String(differences) + " pixels differents");
        proc.editorBeingDeleted(fresh.get()); fresh.reset();
    }
    { // cout de l'ecran quand un accord sonne, contre le meme dessin au repos
        auto cost = [&] { double t = 0; for (int i = 0; i < 100; ++i) { const double start = juce::Time::getMillisecondCounterHiRes(); snapshot(*ed, true); t += juce::Time::getMillisecondCounterHiRes() - start; } return t / 100; };
        const double quiet = cost(); run(2, { juce::MidiMessage::noteOn(1, 48, 1.f), juce::MidiMessage::noteOn(1, 55, 1.f) }); for (int j = 0; j < 8; ++j) { run(3); pump(35); }
        const double playing = cost(); run(2, { juce::MidiMessage::noteOff(1, 48), juce::MidiMessage::noteOff(1, 55) });
        std::printf("INFO   ; dessin complet : %.2f ms au repos, %.2f ms avec un accord\n", quiet, playing);
    }
    savePng(snapshot(*ed, true), out.getChildFile("etire.png"));
    set(kVcfFreq, 0.5f); m.move(504, 57); m.down(); m.drag(0, -44); m.up();
    check(near(get(kVcfFreq), 0.5f + 44.f / 127.f), "glisser VCF FREQ, fenetre etiree : " + juce::String(get(kVcfFreq), 3));

    ed->removeFromDesktop();
    proc.editorBeingDeleted(ed.get()); ed.reset();
    SetCursorPos(realCursor.x, realCursor.y);
}

// L'ancien code (avant l'etape 5) se compile aussi avec ce programme : c'est ainsi que sont faites les photos « avant ».
static void standardError() { juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Load Preset CSV", "This bank could not be copied to the KR106-V2 folder.\nNothing was loaded."); }
#if __has_include("Controls/KR106Theme.h")
static void showError() { KR106PresetDisplay::showLoadError(); }
static bool keepsColours(juce::AlertWindow& a) { return dynamic_cast<KR106DialogLook*>(&a.getLookAndFeel()) != nullptr; }
#else
static void showError() { standardError(); }
static bool keepsColours(juce::AlertWindow&) { return false; }
#endif

// Menus et fenetres (etape 5). Une image par fenetre et par facade ; aucun texte ni clic ne doit avoir change.
static void testWindows(KR106AudioProcessor& proc, const juce::File& out, float scale)
{
    POINT realCursor; GetCursorPos(&realCursor);
    proc.mUIScale = scale; proc.setRateAndBufferSizeDetails(48000.0, 512); proc.prepareToPlay(48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setAlwaysOnTop(true); ed->setTopLeftPosition(0, 0); ed->setVisible(true); ed->addToDesktop(juce::ComponentPeer::windowIsTemporary); pump(300);
    auto& content = *ed->getChildComponent(0);
    const int children = content.getNumChildComponents();
    Mouse m { *ed, scale, {} };
    juce::String model;
    auto shot = [&](const juce::String& name, juce::Component* window = nullptr)
    {
        pump(120);
        if (window == nullptr) m.send({}); // la vraie souris a pu bouger pendant l'attente : reposer le pointeur simule
        const auto img = snapshot(window != nullptr ? *window : *ed, true);
        savePng(img, out.getChildFile(name + "-" + model + ".png"));
        int old = 0; // ancien vert : ni rouge ni bleu
        for (int y = 0; y < img.getHeight(); ++y)
            for (int x = 0; x < img.getWidth(); ++x)
                { const auto c = img.getPixelAt(x, y); if (c.getRed() == 0 && c.getBlue() == 0 && c.getGreen() > 20) ++old; }
        check(old == 0, name + " " + model + " : " + juce::String(old) + " pixels de l'ancien vert");
    };
    auto top = [&] { return content.getChildComponent(content.getNumChildComponents() - 1); };
    auto closed = [&](const juce::String& what) { pump(120); check(content.getNumChildComponents() == children, what + " " + model + " : refermee"); };
    auto escape = [&](const juce::String& what) { top()->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)); closed(what); };
    auto dialog = []() -> juce::AlertWindow*
    {
        for (int i = juce::Desktop::getInstance().getNumComponents(); --i >= 0;)
            if (auto* a = dynamic_cast<juce::AlertWindow*>(juce::Desktop::getInstance().getComponent(i))) return a;
        return nullptr;
    };
    // Menu des reglages : centre ; lignes de 14 px, traits de 1 px, marge de 2 px
    auto openSettings = [&] { m.click(750, 84); return dynamic_cast<KR106MenuSheet*>(top()); };
    auto settingsRow = [&](KR106MenuSheet& s, int rowsAbove, int lines) { return juce::Point<float>(940 / 2.f + s.calcWidth() / 2.f - 20.f, (224 - s.calcHeight()) / 2 + 2.f + rowsAbove * 14.f + lines + 7.f); };

    for (int j106 = 0; j106 < 2; ++j106)
    {
        model = j106 ? "106" : "60";
        proc.getParam(kAdsrMode)->setValueNotifyingHost(static_cast<float>(j106)); proc.setCurrentProgram(j106 ? 171 % proc.getNumPrograms() : 43); pump(700);
        proc.getParam(kAdsrMode)->setValueNotifyingHost(static_cast<float>(j106)); pump(700);
        check(looks106(*ed) == (j106 == 1), "facade " + model + " affichee");

        if (auto* s = openSettings())
        {
            const auto at = settingsRow(*s, 0, 0); m.move(at.x, at.y); shot("menu-reglages");
            auto ticked = [&] { return proc.getParam(kSettingIgnoreVel)->getValue() > 0.5f; };
            const bool a = ticked(); m.click(at.x, at.y); const bool b = ticked(); m.click(at.x, at.y);
            check(a != b && ticked() == a, "menu reglages " + model + " : Ignore MIDI Velocity, un clic coche, un clic decoche");
            escape("menu-reglages");
        }
        else check(false, "menu des reglages ouvert");

        if (auto* s = openSettings()) { const auto at = settingsRow(*s, 8, 2); m.click(at.x, at.y); pump(100); }
        if (auto* v = dynamic_cast<KR106VarianceSheet*>(top()))
        {
            const float x = static_cast<float>(v->getX()), y = static_cast<float>(v->getY());
            m.click(x + 117 * 4.5f, y + 7); // ROBOT TUNE
            m.move(x + 117 * 2.5f, y + 14 * 5.5f); m.down(); m.drag(0, -12); m.up(); m.t += 1000; m.move(x + 117 * 3.5f, y + 14 * 7.5f);
            shot("variance"); m.move(x + 117 * 4.5f, y + 7); m.click(x + 117 * 3.5f, y + 7); shot("variance-human-tune"); // HUMAN TUNE
            m.click(x + 117 * 5.5f, y + 7); closed("variance");
        }
        else check(false, "fenetre de variance ouverte");

        if (auto* s = openSettings()) { const auto at = settingsRow(*s, 9, 2); m.click(at.x, at.y); pump(100); }
        check(content.getNumChildComponents() == children + 1, "aide ouverte");
        m.move(470 - 193 + 5 + 42 + 13, 112 - 60 + 5 + 28 + 13); shot("aide"); m.click(20, 20); closed("aide");

        m.click(850, 93); m.move(300, 100); shot("liste");
        top()->keyPressed(juce::KeyPress('b', juce::ModifierKeys(), 'b')); top()->keyPressed(juce::KeyPress('a', juce::ModifierKeys(), 'a')); m.move(927 + 6, 7); shot("liste-recherche");
        top()->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)); // le premier Echap vide la recherche
        check(content.getNumChildComponents() == children + 1, "liste " + model + " : le premier Echap garde la liste"); escape("liste");
        m.click(850, 93); pump(100); m.click(117 * 2 + 40, 14 * 3 + 7); closed("liste"); check(proc.getCurrentProgram() % 128 == 26, "liste " + model + " : un clic choisit le son " + juce::String(proc.getCurrentProgram() % 128));

        m.click(770, 84); shot("menu-banque-ouvert");
        auto* s = dynamic_cast<KR106MenuSheet*>(top());
        check(s != nullptr, "menu de la banque ouvert");
        if (s != nullptr)
        {
            const float x = 789.f - s->calcWidth() / 2.f, y = (224 - s->calcHeight()) / 2 + 2.f;
            m.move(x, y + 7); shot("menu-banque"); m.click(x, y + 7); pump(300);
            if (auto* a = dialog())
            {
                shot("sauver", a);
                auto* box = a->getComboBoxComponent("group"); box->showPopup();
                for (int i = juce::Desktop::getInstance().getNumComponents(); --i >= 0;)
                    if (auto* c = juce::Desktop::getInstance().getComponent(i); c != a && c != ed.get() && c->isVisible() && c->getHeight() > 60) { shot("sauver-liste", c); break; }
                box->hidePopup(); juce::PopupMenu::dismissAllActiveMenus(); pump(100);
                a->exitModalState(0); pump(200); check(dialog() == nullptr, "fenetre Sauver " + model + " : Annuler la referme");
            }
            else check(false, "fenetre Sauver ouverte");
            m.click(770, 84); m.click(x, y + 14 + 7); pump(300);
            if (auto* a = dialog()) { shot("effacer", a); a->exitModalState(0); pump(200); check(dialog() == nullptr, "fenetre Effacer " + model + " : Annuler la referme"); }
            else check(false, "fenetre Effacer ouverte");
        }

        m.move(504, 57); pump(400); shot("infobulle"); // deux lignes
        m.move(504, 57); m.down(); m.up(); m.t += 60; m.down(); m.up(); m.t += 1000; pump(150); shot("saisie");
        for (auto* ch : content.getChildren()) if (auto* te = dynamic_cast<juce::TextEditor*>(ch)) { te->onEscapeKey(); break; }
        closed("saisie");
        m.click(504, 57, juce::ModifierKeys::rightButtonModifier); shot("midi-learn"); proc.cancelMidiLearn(); m.move(480, 100); pump(200);

        m.move(750, 84); shot("survol-engrenage"); // icone
        m.click(130, 62, juce::ModifierKeys::rightButtonModifier); shot("midi-learn-bouton"); proc.cancelMidiLearn();
        m.click(179, 55, juce::ModifierKeys::rightButtonModifier); shot("midi-learn-levier"); proc.cancelMidiLearn(); m.move(480, 100); pump(200);

        standardError(); pump(200); juce::Rectangle<int> original;
        if (auto* a = dialog()) { original = a->getBounds(); a->exitModalState(0); pump(200); }
        showError(); pump(200);
        if (auto* a = dialog()) check(a->getBounds() == original, "fenetre d'erreur " + model + " : meme taille et meme place que l'originale (" + original.toString() + ")");
        if (auto* a = dialog()) { shot("erreur", a); static_cast<juce::Component*>(a)->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)); pump(300); check(dialog() == nullptr, "fenetre d'erreur " + model + " : Echap la referme"); }
        else check(false, "fenetre d'erreur ouverte");

        if (openSettings() != nullptr) // la facade change pendant qu'un menu est ouvert
        {
            proc.getParam(kAdsrMode)->setValueNotifyingHost(static_cast<float>(1 - j106)); pump(700);
            check(looks106(*ed) == (j106 == 0) && dynamic_cast<KR106MenuSheet*>(top()) != nullptr, "bascule depuis " + model + " : la facade change, le menu reste ouvert");
            shot("bascule-menu-ouvert"); escape("bascule-menu-ouvert");
        }
    }
    // Le plugin est ferme pendant qu'une fenetre Sauver est ouverte : elle garde ses couleurs et se referme sans planter
    m.click(770, 84);
    if (auto* s = dynamic_cast<KR106MenuSheet*>(top())) m.click(789.f - s->calcWidth() / 2.f, (224 - s->calcHeight()) / 2 + 9.f);
    pump(300);
    ed->removeFromDesktop(); proc.editorBeingDeleted(ed.get()); ed.reset(); pump(200);
    if (auto* a = dialog())
    {
        check(keepsColours(*a), "plugin ferme, fenetre Sauver ouverte : elle garde ses couleurs");
        a->exitModalState(0); pump(300); check(dialog() == nullptr, "plugin ferme : la fenetre Sauver se referme");
    }
    else check(false, "plugin ferme : fenetre Sauver encore ouverte");
    // Le plugin est ferme pendant une saisie
    ed.reset(proc.createEditor()); ed->setAlwaysOnTop(true); ed->setTopLeftPosition(0, 0); ed->setVisible(true); ed->addToDesktop(juce::ComponentPeer::windowIsTemporary); pump(300);
    Mouse m2 { *ed, scale, {} };
    m2.move(504, 57); m2.down(); m2.up(); m2.t += 60; m2.down(); m2.up(); pump(150);
    bool typing = false;
    for (auto* ch : ed->getChildComponent(0)->getChildren()) typing |= dynamic_cast<juce::TextEditor*>(ch) != nullptr;
    ed->removeFromDesktop(); proc.editorBeingDeleted(ed.get()); ed.reset(); pump(200);
    check(typing, "plugin ferme pendant une saisie : pas de plantage");
    SetCursorPos(realCursor.x, realCursor.y);
}

// La fenetre ne depasse pas l'ecran : le calcul sur des ecrans types, puis la vraie fenetre et le menu sur celui-ci.
static void testScreen(KR106AudioProcessor& proc, const juce::File& out)
{
    const int sizes[][2] = { { 800, 560 }, { 1280, 680 }, { 1366, 728 }, { 1536, 824 }, { 1920, 1040 }, { 2560, 1400 }, { 3840, 2100 } };
    for (auto& sz : sizes)
        for (float wanted : { 1.f, 1.5f, 2.f, 3.f })
        {
            float best = 1.f; // reference independante : la plus grande taille du menu <= voulue qui tient
            for (float p : { 1.f, 1.5f, 2.f, 3.f })
                if (p <= wanted && 940 * p <= sz[0] && 224 * p <= sz[1]) best = p;
            const float got = KR106Editor::fitScale(wanted, { 0, 0, sz[0], sz[1] });
            check(got == best, "calcul : ecran " + juce::String(sz[0]) + "x" + juce::String(sz[1]) + ", voulu "
                  + juce::String(juce::roundToInt(wanted * 100)) + " % -> " + juce::String(juce::roundToInt(got * 100)) + " %");
        }
    check(KR106Editor::fitScale(3.f, {}) == 3.f, "calcul : ecran inconnu, rien ne change");

    const auto area = juce::Desktop::getInstance().getDisplays().getDisplayForPoint(juce::Desktop::getMousePosition())->userArea;
    std::printf("INFO   ; zone utile de cet ecran : %d x %d\n", area.getWidth(), area.getHeight());
    for (float wanted : { 1.f, 2.f, 3.f })
    {
        proc.mUIScale = wanted;
        std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
        const float shown = KR106Editor::fitScale(wanted, area);
        const juce::String name = juce::String(juce::roundToInt(wanted * 100)) + " % enregistre : fenetre " + juce::String(ed->getWidth()) + "x" + juce::String(ed->getHeight());
        check(ed->getWidth() <= area.getWidth() && ed->getHeight() <= area.getHeight() && ed->getWidth() == juce::roundToInt(940 * shown), name);
        check(proc.mUIScale == wanted, name + " ; preference conservee");

        ed->setAlwaysOnTop(true); ed->setTopLeftPosition(0, 0); ed->setVisible(true); ed->addToDesktop(juce::ComponentPeer::windowIsTemporary); pump(300);
        auto& content = *ed->getChildComponent(0);
        const int children = content.getNumChildComponents();
        Mouse m { *ed, shown, {} };
        for (int row = 0; row < 4; ++row)
        {
            const float size = row == 0 ? 1.f : row == 1 ? 1.5f : row == 2 ? 2.f : 3.f;
            if (KR106Editor::fitScale(size, area) == size) continue;
            m.click(750, 84);
            auto* sheet = dynamic_cast<KR106MenuSheet*>(content.getChildComponent(content.getNumChildComponents() - 1));
            if (sheet == nullptr) { check(false, "menu ouvert"); break; }
            savePng(snapshot(*ed, true), out.getChildFile("menu-" + juce::String(juce::roundToInt(wanted * 100)) + ".png"));
            const int width = ed->getWidth();
            m.click(940 / 2.f - sheet->calcWidth() / 2.f + 20.f, (224 - sheet->calcHeight()) / 2 + 2.f + row * 14.f + 7.f);
            pump(150);
            check(ed->getWidth() == width && proc.mUIScale == wanted, name + " ; ligne grisee " + juce::String(juce::roundToInt(size * 100)) + " % sans effet");
            if (content.getNumChildComponents() > children) content.getChildComponent(content.getNumChildComponents() - 1)->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey));
            pump(150);
        }
        proc.editorBeingDeleted(ed.get());
    }
}

// Fenetre portante, comme celle du plugin VST3 : elle suit la taille reelle de l'editeur mis a l'echelle.
struct Holder : juce::Component
{
    void childBoundsChanged(juce::Component* c) override { const auto b = getLocalArea(c, c->getLocalBounds()); setSize(b.getWidth(), b.getHeight()); }
};

// Le logiciel hote agrandit l'editeur (Windows 125 % ou 150 %) apres l'avoir cree : rien ne doit depasser l'ecran.
static void testHostScale(KR106AudioProcessor& proc, const juce::File& out)
{
    const auto area = juce::Desktop::getInstance().getDisplays().getDisplayForPoint(juce::Desktop::getMousePosition())->userArea;
    for (float host : { 1.f, 1.25f, 1.5f })
        for (float wanted : { 2.f, 3.f })
        {
            proc.mUIScale = wanted;
            std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
            ed->setScaleFactor(host);
            Holder holder; holder.addAndMakeVisible(*ed); holder.childBoundsChanged(ed.get());
            holder.setAlwaysOnTop(true); holder.setTopLeftPosition(0, 0); holder.setVisible(true); holder.addToDesktop(juce::ComponentPeer::windowIsTemporary); pump(500);
            const float shown = KR106Editor::fitScale(wanted, { 0, 0, static_cast<int>(area.getWidth() / host), static_cast<int>(area.getHeight() / host) });
            const int real = ed->getScreenBounds().getWidth();
            const juce::String name = "hote a " + juce::String(juce::roundToInt(host * 100)) + " %, " + juce::String(juce::roundToInt(wanted * 100)) + " % enregistre : largeur reelle " + juce::String(real);
            check(real <= area.getWidth() && std::abs(real - 940 * shown * host) <= 2.f, name);
            check(proc.mUIScale == wanted, name + " ; preference conservee");

            auto& content = *ed->getChildComponent(0);
            const int children = content.getNumChildComponents();
            Mouse m { *ed, shown * host, {} };
            auto row = [&](int index) // ouvre le menu et clique la ligne de taille voulue
            {
                m.click(750, 84);
                auto* sheet = dynamic_cast<KR106MenuSheet*>(content.getChildComponent(content.getNumChildComponents() - 1));
                if (sheet == nullptr) { check(false, name + " ; menu ouvert"); return; }
                if (index == 3) savePng(snapshot(*ed, true), out.getChildFile("hote-" + juce::String(juce::roundToInt(host * 100)) + ".png"));
                m.click(940 / 2.f - sheet->calcWidth() / 2.f + 20.f, (224 - sheet->calcHeight()) / 2 + 2.f + index * 14.f + 7.f);
                pump(200);
                if (content.getNumChildComponents() > children) content.getChildComponent(content.getNumChildComponents() - 1)->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey));
                pump(100);
            };
            row(3); // 300 % : ne tient sur aucun de ces cas
            check(ed->getScreenBounds().getWidth() == real && proc.mUIScale == wanted, name + " ; 300 % grise, sans effet");
            const int index = shown == 1.f ? 0 : shown == 1.5f ? 1 : 2; // la taille deja cochee
            row(index);
            check(proc.mUIScale == shown, name + " ; cliquer la taille cochee l'enregistre");
            holder.removeFromDesktop();
            proc.editorBeingDeleted(ed.get());
        }
}

// Une taille posee par le logiciel hote avant l'affichage, et qui tient, n'est pas remplacee.
static void testHostSize(KR106AudioProcessor& proc)
{
    proc.mUIScale = 2.f;
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(1371, juce::roundToInt(1371 * 224 / 940.0));
    ed->setTopLeftPosition(0, 0); ed->setVisible(true); ed->addToDesktop(juce::ComponentPeer::windowIsTemporary); pump(500);
    check(ed->getWidth() == 1371, "taille posee par l'hote avant l'affichage conservee : " + juce::String(ed->getWidth()));
    proc.editorBeingDeleted(ed.get());
}

int main(int argc, char** argv)
{
    if (argc < 3) { std::puts("Usage : verif_habillage <dossier de sortie> <banque.csv>"); return 2; }
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const auto out = cwd.getChildFile(juce::String::fromUTF8(argv[1]));
    const auto bank = cwd.getChildFile(juce::String::fromUTF8(argv[2]));
    if (!out.getChildFile("natif").createDirectory() || !out.getChildFile("logiciel").createDirectory() || !bank.existsAsFile()) { std::puts("Dossier ou banque introuvable"); return 2; }

    juce::ScopedJuceInitialiser_GUI gui;
    const auto settings = KR106PresetManager::getSettingsFile();
    const bool hadSettings = settings.existsAsFile();
    const auto settingsBefore = settings.loadFileAsString();

    const juce::String part = argc > 3 ? argv[3] : "";
    auto wanted = [&](const char* name) { return part.isEmpty() || part == name; };
    if (wanted("banque"))
    { // 1. Banque de sons : l'originale ne doit jamais etre ecrite
        KR106AudioProcessor proc;
        juce::MemoryBlock before, after;
        bank.loadFileAsData(before);
        const bool loaded = proc.reloadPresetsFromFile(bank);
        const auto active = proc.mPresetMgr.getActiveCSVPath();
        check(loaded && active.isAChildOf(KR106PresetManager::getAppDataDir()), "banque chargee depuis une copie : " + active.getFileName());
        proc.renameCurrentPreset("ESSAI COPIE");
        bank.loadFileAsData(after);
        check(before == after, "banque d'origine identique apres avoir sauve un son");
        check(active.loadFileAsString().contains("ESSAI COPIE"), "le son sauve est dans la copie");
        check(proc.reloadPresetsFromFile(active) && proc.mPresetMgr.getActiveCSVPath() == active, "recharger la copie n'en cree pas une autre");
        if (active.isAChildOf(KR106PresetManager::getAppDataDir()) && active != KR106PresetManager::getDefaultCSVPath())
            active.deleteFile();
        if (hadSettings) settings.replaceWithText(settingsBefore); else settings.deleteFile();
    }

    KR106AudioProcessor proc;
    auto set = [&](int idx, float v) { proc.getParam(idx)->setValueNotifyingHost(v); };

    // 2. Images : cinq etats, deux facades, cinq tailles. Memes etats que rendre_maquette.py.
    if (wanted("images"))
        for (float scale : { 1.f, 1.25f, 1.5f, 2.f, 3.f })
            for (int j106 = 0; j106 < 2; ++j106)
            {
                proc.mUIScale = scale;
                proc.setCurrentProgram(0); // le nom affiche commence par A11, comme dans la maquette
                set(kAdsrMode, static_cast<float>(j106)); // avant l'ouverture : la minuterie ne tourne pas ici
                const double opened = juce::Time::getMillisecondCounterHiRes();
                std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
                const double ready = juce::Time::getMillisecondCounterHiRes();
                snapshot(*ed, true); // prepare toutes les pieces a cette taille
                std::printf("INFO   ; facade %s a %d %% : ouverture %.0f ms, premier dessin %.0f ms\n", j106 ? "106" : "60", juce::roundToInt(scale * 100), ready - opened, juce::Time::getMillisecondCounterHiRes() - ready);
                const juce::String base = juce::String(j106 ? "106-" : "60-") + juce::String(juce::roundToInt(scale * 100)) + "-";
                auto all = [&](float t)
                {
                    for (int i : { kBenderDco, kBenderVcf, kBenderLfo, kArpRate, kLfoRate, kLfoDelay, kDcoLfo, kDcoPwm, kDcoSub, kDcoNoise, kVcfFreq, kVcfRes, kVcfEnv, kVcfLfo, kVcfKbd,
                                   kVcaLevel, kEnvA, kEnvD, kEnvS, kEnvR, kBender, kTuning, kPortaRate, kMasterVol, kOctTranspose, kArpMode, kArpRange, kPwmMode, kPortaMode }) set(i, t);
                    for (int i : { kTranspose, kHold, kArpeggio, kDcoPulse, kDcoSaw, kDcoSubSw, kChorusI, kChorusII, kLfoMode, kVcfEnvInv, kVcaMode }) set(i, t < 0.5f ? 0.f : 1.f);
                    set(kHpfFreq, t == 0.5f ? 1.f / 3.f : t); set(kPower, 1.f); set(kAdsrMode, static_cast<float>(j106));
                };
                auto save = [&](const juce::String& state)
                {
                    for (bool native : { true, false })
                        if ((native || state == "v50") && !savePng(snapshot(*ed, native), out.getChildFile(native ? "natif" : "logiciel").getChildFile(base + state + ".png")))
                            check(false, "image enregistree : " + base + state);
                };
                all(0.f);
                for (int v : { 0, 50, 100 }) { all(v / 100.f); save("v" + juce::String(v)); }
                set(kPower, 0.f); save("eteint");
                all(0.f);
                auto& content = *ed->getChildComponent(0);
                for (auto* ch : content.getChildren())
                    if (auto* keys = dynamic_cast<KR106Keyboard*>(ch))
                        for (int n : { 0, 1, 2, 14, 15, 18, 27, 40, 41, 59 }) keys->setNoteFromMidi(36 + n, true);
                if (auto* pulse = content.getComponentAt(385, 62)) // PULSE maintenu enfonce
                {
                    const auto now = juce::Time::getCurrentTime();
                    pulse->mouseDown({ juce::Desktop::getInstance().getMainMouseSource(), { 8.f, 19.f }, juce::ModifierKeys::leftButtonModifier, 1.f, 0.f, 0.f, 0.f, 0.f,
                                       pulse, pulse, now, { 8.f, 19.f }, now, 1, false });
                }
                save("appuye");
                proc.editorBeingDeleted(ed.get());
            }

    // 3. La facade suit le reglage. Aucun son n'est demande au moteur : c'est aussi le cas « lecture arretee ».
    if (wanted("suivi"))
    {
        set(kAdsrMode, 1.f);
        juce::MemoryBlock state106;
        proc.getStateInformation(state106);
        proc.mUIScale = 3.f; // pire cas : la facade doit etre preparee en grand au premier changement
        std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
        check(looks106(*ed), "ouverture avec le reglage deja sur 106");
        std::vector<Follow::Step> steps {
            { "interrupteur, lecture arretee", [&] { set(kAdsrMode, 0.f); return false; } },
            { "automatisation depuis un autre fil", [&] { std::thread([&] { set(kAdsrMode, 1.f); }).join(); return true; } },
            { "changement de son", [&] { proc.setCurrentProgram(proc.getCurrentProgram() == 5 ? 6 : 5); return proc.getParam(kAdsrMode)->getValue() > 0.5f; } },
            { "retour a 60", [&] { set(kAdsrMode, 0.f); return false; } },
            { "changement de son sur 60", [&] { proc.setCurrentProgram(proc.getCurrentProgram() == 5 ? 6 : 5); return false; } },
            { "reouverture d'un projet enregistre sur 106", [&] { proc.setStateInformation(state106.getData(), static_cast<int>(state106.getSize())); return true; } },
            { "extinction (POWER), facade inchangee", [&] { set(kPower, 0.f); return true; } },
            { "interrupteur, plugin eteint", [&] { set(kAdsrMode, 0.f); return false; } },
            { "interrupteur, plugin eteint (retour)", [&] { set(kAdsrMode, 1.f); return true; } },
            { "rallumage puis interrupteur", [&] { set(kPower, 1.f); set(kAdsrMode, 0.f); return false; } } };
        // Vingt changements de plus, plugin eteint (minuterie lente), a des instants differents
        steps.push_back({ "extinction (POWER) sur 60", [&] { set(kPower, 0.f); return false; } });
        for (int i = 0; i < 20; ++i)
            steps.push_back({ "interrupteur, plugin eteint, essai " + juce::String(i + 1), [&, i] { set(kAdsrMode, i % 2 ? 0.f : 1.f); return i % 2 == 0; } });
        Follow follow(*dynamic_cast<KR106Editor*>(ed.get()), std::move(steps));
        juce::MessageManager::getInstance()->runDispatchLoop();
        proc.editorBeingDeleted(ed.get());
    }
    if (wanted("souris"))
    {
        testMouse(proc, out);
        if (hadSettings) settings.replaceWithText(settingsBefore); else settings.deleteFile();
    }
    if (wanted("fenetres"))
    {
        testWindows(proc, out, 2.f);
        const auto small = out.getChildFile("taille-100"); small.createDirectory(); testWindows(proc, small, 1.f);
        if (hadSettings) settings.replaceWithText(settingsBefore); else settings.deleteFile();
    }
    if (wanted("ecran"))
    {
        testScreen(proc, out);
        testHostScale(proc, out);
        testHostSize(proc);
        if (hadSettings) settings.replaceWithText(settingsBefore); else settings.deleteFile();
    }
    std::printf("%s\n", failures ? "ECHEC" : "TOUT PASSE");
    return failures ? 1 : 0;
}
