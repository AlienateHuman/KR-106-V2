// Critere 2 du plan : le son n'a pas change. Joue le PROCESSEUR COMPLET du plugin (pas seulement son
// moteur) hors temps reel, et ecrit une empreinte de chaque passage. Le meme fichier se compile contre
// le code d'origine et contre KR-106 V2 : les deux textes de sortie doivent etre identiques.
//
// Usage : rendre_son <dossier de sortie> [ouverte] [casse] [clics] [60 | 106]
//   60, 106 : un seul modele, pour lancer les deux moities en meme temps
//   clics   : pas de son ; memes gestes de souris partout sur la fenetre, reglages et MIDI notes a chaque fois
//   ouverte : l'interface est affichee et dessinee pendant le rendu
//   casse   : temoin ; VCF FREQ est decale de 0,001 pendant un seul passage, la comparaison doit echouer
//
// empreintes.txt : une ligne par passage (empreinte des echantillons, empreinte du MIDI sorti, crete, niveau)
// sons.txt       : tous les reglages de tous les sons, tels que le plugin les charge
// *.raw          : les passages de la melodie, en flottants 32 bits, pour la soustraction
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <vector>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <algorithm>

static constexpr double kRate = 48000.0;

struct Transport : juce::AudioPlayHead
{
    juce::int64 pos = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i; i.setBpm(127.0); i.setIsPlaying(true); i.setTimeInSamples(pos);
        i.setPpqPosition(static_cast<double>(pos) / kRate * 127.0 / 60.0); return i;
    }
};

static juce::uint64 fnv(juce::uint64 h, const void* data, size_t n)
{
    for (auto* p = static_cast<const unsigned char*>(data); n-- > 0; ++p) h = (h ^ *p) * 1099511628211ull;
    return h;
}

struct Event { double t; std::function<void(KR106AudioProcessor&, juce::MidiBuffer&, int)> go; };
static Event on(double t, int n, int v = 100) { return { t, [=](auto&, auto& m, int s) { m.addEvent(juce::MidiMessage::noteOn(1, n, (juce::uint8) v), s); } }; }
static Event off(double t, int n) { return { t, [=](auto&, auto& m, int s) { m.addEvent(juce::MidiMessage::noteOff(1, n), s); } }; }
static Event cc(double t, int c, int v) { return { t, [=](auto&, auto& m, int s) { m.addEvent(juce::MidiMessage::controllerEvent(1, c, v), s); } }; }
static Event bend(double t, int v) { return { t, [=](auto&, auto& m, int s) { m.addEvent(juce::MidiMessage::pitchWheel(1, v), s); } }; }
static void set(KR106AudioProcessor& p, int i, float v) { auto* q = p.getParam(i); q->setValueNotifyingHost(q->convertTo0to1(v)); }
static Event par(double t, int i, float v) { return { t, [=](auto& p, auto&, int) { set(p, i, v); } }; }

static void pump() { for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);) { TranslateMessage(&m); DispatchMessageW(&m); } }

struct Runner
{
    juce::File out; FILE* text; bool open; bool broken; int first = 0, last = 1; // modeles
    int passages = 0;

    // Un passage : processeur neuf, reglages, evenements, tailles de bloc irregulieres (toujours les memes)
    void play(const juce::String& name, double seconds, const std::function<void(KR106AudioProcessor&)>& setup, const std::vector<Event>& events, bool keep, KR106AudioProcessor* shared = nullptr)
    {
        std::unique_ptr<KR106AudioProcessor> own; if (shared == nullptr) { own.reset(new KR106AudioProcessor()); shared = own.get(); }
        auto& p = *shared; Transport tr; p.setPlayHead(&tr);
        setup(p);
        if (broken && name == "melodie 106 A11") { auto* q = p.getParam(kVcfFreq); q->setValueNotifyingHost(q->getValue() - 0.001f); }
        p.setRateAndBufferSizeDetails(kRate, 512); p.prepareToPlay(kRate, 512);
        std::unique_ptr<juce::AudioProcessorEditor> ed;
        if (open && own != nullptr) { ed.reset(p.createEditor()); ed->setTopLeftPosition(0, 0); ed->setVisible(true); ed->addToDesktop(juce::ComponentPeer::windowIsTemporary); }

        const int total = static_cast<int>(seconds * kRate); const int sizes[] = { 512, 64, 333, 512, 1, 128, 480 };
        juce::uint64 h = 14695981039346656037ull, hm = h; float peak = 0; double sum = 0; std::vector<float> all;
        size_t next = 0;
        for (int at = 0, k = 0; at < total; ++k)
        {
            const int n = juce::jmin(sizes[k % 7], total - at);
            juce::AudioBuffer<float> b(2, n); b.clear(); juce::MidiBuffer m;
            while (next < events.size() && events[next].t * kRate < at + n) { events[next].go(p, m, juce::jmax(0, static_cast<int>(events[next].t * kRate) - at)); ++next; }
            tr.pos = at; p.processBlock(b, m);
            for (int c = 0; c < 2; ++c)
            {
                const float* s = b.getReadPointer(c); h = fnv(h, s, sizeof(float) * (size_t) n);
                for (int i = 0; i < n; ++i) { peak = juce::jmax(peak, std::abs(s[i])); sum += s[i] * (double) s[i]; if (keep) all.push_back(s[i]); }
            }
            for (const auto e : m) { const auto x = e.getMessage(); hm = fnv(hm, x.getRawData(), (size_t) x.getRawDataSize()); hm = fnv(hm, &e.samplePosition, sizeof(int)); }
            at += n;
            if (ed != nullptr && k % 8 == 0) pump();
        }
        std::fprintf(text, "%s;%016llx;%016llx;%.9g;%.9g;moteur %s;%s\n", name.toRawUTF8(), (unsigned long long) h, (unsigned long long) hm, peak, std::sqrt(sum / (2.0 * total)), p.mDSP.mSynthModel == kr106::kJ106 ? "106" : "60", p.getProgramName(p.getCurrentProgram()).toRawUTF8());
        if (keep) out.getChildFile(name.replaceCharacter(' ', '-') + ".raw").replaceWithData(all.data(), all.size() * sizeof(float));
        ++passages;
        if (ed != nullptr) { ed->removeFromDesktop(); ed.reset(); }
        p.setPlayHead(nullptr);
    }
};

static void factory(KR106AudioProcessor& p, int model, int program) // comme l'interface : le modele d'abord, puis le son
{
    set(p, kAdsrMode, (float) model); p.setRateAndBufferSizeDetails(kRate, 512); p.prepareToPlay(kRate, 512); // le moteur prend le modele
    p.setCurrentProgram(program); set(p, kAdsrMode, (float) model);
}

// Les memes gestes, tous les 4 pixels de base, envoyes a la piece qui se trouve sous le point.
// Les zones a menu (ecran, nom du son, deux icones) ne sont pas touchees : elles ont leur propre essai.
static void clicks(Runner& r)
{
    static const char* gestures[] = { "clic", "glisse", "glisse-maj", "glisse-ctrl", "double", "molette" };
    for (int model = r.first; model <= r.last; ++model)
    {
        KR106AudioProcessor p; p.mUIScale = 1.f; factory(p, model, 5);
        std::vector<float> base; for (int i = 0; i < kNumParams; ++i) base.push_back(p.getParam(i)->getValue());
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor()); ed->setSize(940, 224); ed->setVisible(true); // visible, sans fenetre : la vraie souris ne peut rien y changer
        juce::AudioBuffer<float> b(2, 64); juce::MidiBuffer m; auto src = juce::Desktop::getInstance().getMainMouseSource();
        juce::uint64 total = 0; int changed = 0, n = 0, typed = 0, stuck = 0;
        for (int y = 2; y < 224; y += 4)
            for (int x = 2; x < 940; x += 4)
            {
                auto* c = ed->getComponentAt(x, y); if (c == nullptr) continue;
                juce::String zone(typeid(*c).name());
                if (zone.contains("Scope") || zone.contains("PresetDisplay") || zone.contains("IconButton")) continue;
                if (c == ed.get() || c->getParentComponent() == ed.get()) zone = "fond"; else zone = zone + " " + ed->getLocalArea(c, c->getLocalBounds()).toString();
                for (int g = 0; g < 6; ++g)
                {
                    for (int i = 0; i < kNumParams; ++i) if (p.getParam(i)->getValue() != base[(size_t) i]) p.getParam(i)->setValueNotifyingHost(base[(size_t) i]);
                    m.clear(); p.processBlock(b, m); m.clear();
                    juce::uint64 h = 14695981039346656037ull; ++n; bool moved = false;
                    auto note = [&] { for (int i = 0; i < kNumParams; ++i) { const float v = p.getParam(i)->getValue(); moved = moved || v != base[(size_t) i]; h = fnv(h, &v, sizeof v); }
                                      m.clear(); p.processBlock(b, m); for (const auto e : m) { h = fnv(h, e.data, (size_t) e.numBytes); moved = true; } };
                    const auto start = c->getLocalPoint(ed.get(), juce::Point<float>((float) x, (float) y)); const auto t0 = juce::Time::getCurrentTime();
                    int mods = juce::ModifierKeys::leftButtonModifier; if (g == 2) mods |= juce::ModifierKeys::shiftModifier; if (g == 3) mods |= juce::ModifierKeys::ctrlModifier;
                    auto ev = [&](float dx, float dy, int clicks, bool dragged, int md) { return juce::MouseEvent(src, start + juce::Point<float>(dx, dy), md, 1.f, 0.f, 0.f, 0.f, 0.f, c, c, t0, start, t0, clicks, dragged); };
                    if (g == 5) { juce::MouseWheelDetails w; w.deltaX = 0; w.deltaY = 0.25f; w.isReversed = false; w.isSmooth = false; w.isInertial = false;
                                  c->mouseWheelMove(ev(0, 0, 0, false, 0), w); note(); w.deltaY = -0.5f; c->mouseWheelMove(ev(0, 0, 0, false, 0), w); note(); }
                    else
                    {
                        c->mouseDown(ev(0, 0, 1, false, mods)); note();
                        if (g >= 1 && g <= 3) for (auto d : { juce::Point<float>(2, -5), { 6, -13 }, { -9, 4 }, { -3, 21 } }) { c->mouseDrag(ev(d.x, d.y, 1, true, mods)); note(); }
                        c->mouseUp(ev(g >= 1 && g <= 3 ? -3.f : 0.f, g >= 1 && g <= 3 ? 21.f : 0.f, 1, g >= 1 && g <= 3, mods)); note();
                        if (g == 4) { c->mouseDown(ev(0, 0, 2, false, mods)); c->mouseDoubleClick(ev(0, 0, 2, false, mods)); c->mouseUp(ev(0, 0, 2, false, mods)); note();
                            // une case de saisie s'est ouverte : la fermer, sinon elle cache les pieces voisines
                            std::function<juce::TextEditor*(juce::Component&)> box = [&](juce::Component& in) -> juce::TextEditor* { for (auto* k : in.getChildren()) { if (auto* t = dynamic_cast<juce::TextEditor*>(k)) if (t->isVisible()) return t; if (auto* t = box(*k)) return t; } return nullptr; };
                            if (auto* t = box(*ed)) { ++typed; if (t->onEscapeKey) t->onEscapeKey(); pump(); if (box(*ed) != nullptr) ++stuck; }
                        }
                    }
                    if (r.broken && x == 502 && y == 58 && g == 1) h ^= 1;
                    total = fnv(total, &h, sizeof h); changed += moved;
                    std::fprintf(r.text, "%s;%d;%d;%s;%s;%016llx;%d\n", model ? "106" : "60", x, y, gestures[g], zone.toRawUTF8(), (unsigned long long) h, (int) moved);
                }
            }
        std::printf("mode %s : %d gestes, %d ont change quelque chose, %d cases de saisie ouvertes, %d restees ouvertes\n", model ? "106" : "60", n, changed, typed, stuck);
        if (n == 0) std::printf("AUCUN GESTE : essai nul\n");
    }
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) return 2;
    Runner r; r.out = juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]); r.out.createDirectory();
    auto has = [&](const char* w) { for (int i = 2; i < argc; ++i) if (std::strcmp(argv[i], w) == 0) return true; return false; };
    r.open = has("ouverte"); r.broken = has("casse"); if (has("60")) r.last = 0; if (has("106")) r.first = 1;
    r.text = std::fopen(r.out.getChildFile("empreintes.txt").getFullPathName().toRawUTF8(), "wb");
    if (has("clics")) { clicks(r); std::fclose(r.text); return 0; }
    const double t0 = juce::Time::getMillisecondCounterHiRes();

    {   // les sons d'usine, tels que charges
        KR106AudioProcessor p; FILE* f = std::fopen(r.out.getChildFile("sons.txt").getFullPathName().toRawUTF8(), "wb");
        int n = 0;
        for (auto& s : p.mPresetMgr.mPresets) { std::fprintf(f, "%d;%s", n++, s.name.toRawUTF8()); for (float v : s.values) std::fprintf(f, ";%.9g", v); std::fputs("\n", f); }
        for (int i = 0; i < kNumParams; ++i) { auto* q = p.getParam(i); std::fprintf(f, "parametre %d;%s;%.9g;%s;%s;%s\n", i, q->getName(64).toRawUTF8(), q->getDefaultValue(), q->getText(0.f, 64).toRawUTF8(), q->getText(0.37f, 64).toRawUTF8(), q->getText(1.f, 64).toRawUTF8()); }
        std::fclose(f);
    }

    // 1. Chaque son d'usine, dans les deux modeles : accord avec velocites, molette, relachement
    const std::vector<Event> chord { on(0.01, 48, 40), on(0.02, 60, 100), on(0.03, 64, 127), on(0.20, 67, 80), bend(0.30, 12000), cc(0.35, 1, 90), bend(0.45, 8192), off(0.50, 48), off(0.50, 60), off(0.50, 64), off(0.50, 67) };
    if (!r.open)
        for (int model = r.first; model <= r.last; ++model)
        {
            KR106AudioProcessor p;
            for (int i = 0; i < 128; ++i)
                r.play("son " + juce::String(model ? "106 " : "60 ") + juce::String(i), 0.8, [&](auto& q) { factory(q, model, i); set(q, kSettingIgnoreVel, 0.f); }, chord, false, &p);
        }

    // 2. Une melodie de 8 s, avec tout ce qui se touche en jouant
    std::vector<Event> tune;
    const int notes[] = { 45, 57, 60, 64, 67, 72, 69, 64, 52, 59, 62, 67, 71, 74, 71, 67 };
    for (int i = 0; i < 16; ++i) { tune.push_back(on(0.05 + i * 0.4, notes[i], 60 + i * 4)); tune.push_back(off(0.05 + i * 0.4 + (i % 3 == 0 ? 0.7 : 0.3), notes[i])); }
    for (int i = 0; i < 40; ++i) tune.push_back(par(1.0 + i * 0.05, kVcfFreq, 0.2f + 0.7f * (i % 20) / 20.f));
    tune.push_back(par(3.0, kVcfRes, 0.8f)); tune.push_back(cc(3.5, 64, 127)); tune.push_back(cc(4.5, 64, 0)); tune.push_back(par(5.0, kDcoLfo, 0.5f));
    tune.push_back(bend(5.2, 16383)); tune.push_back(bend(5.6, 0)); tune.push_back(bend(6.0, 8192)); tune.push_back(par(6.2, kChorusII, 1.f)); tune.push_back(cc(6.5, 1, 127));
    std::stable_sort(tune.begin(), tune.end(), [](auto& a, auto& b) { return a.t < b.t; });
    for (int model = r.first; model <= r.last; ++model)
        for (int prog : { 0, 13, 43, 90 })
            r.play("melodie " + juce::String(model ? "106 " : "60 ") + (prog == 0 ? "A11" : juce::String(prog)), 8.0, [=](auto& q) { factory(q, model, prog); }, tune, true);

    // 3. Chaque fonction qui change le jeu, une a la fois, puis sauvegarde et rappel de l'etat complet
    struct Case { const char* name; std::vector<std::pair<int, float>> values; };
    const Case cases[] = {
        { "arpege",        { { kArpeggio, 1.f }, { kArpMode, 1.f }, { kArpRange, 2.f }, { kArpRate, 0.8f } } },
        { "arpege-tempo",  { { kArpeggio, 1.f }, { kSettingArpSync, 1.f }, { kArpQuantize, 6.f } } },
        { "lfo-tempo",     { { kSettingLfoSync, 1.f }, { kDcoLfo, 0.6f }, { kVcfLfo, 0.6f } } },
        { "hold",          { { kHold, 1.f } } },
        { "transposition", { { kTransposeOffset, 7.f } } },
        { "porta-mono",    { { kPortaMode, 0.f }, { kPortaRate, 0.5f } } },
        { "porta-poly2",   { { kPortaMode, 2.f }, { kPortaRate, 0.5f } } },
        { "10-voix",       { { kSettingVoices, 10.f } } },
        { "filtre-1x",     { { kSettingOversample, 1.f } } },
        { "filtre-4x",     { { kSettingOversample, 4.f } } },
        { "table-ondes",   { { kSettingOscMode, 0.f } } },
        { "bruit",         { { kDcoNoise, 1.f } } },
        { "chorus-I-II",   { { kChorusOff, 0.f }, { kChorusI, 1.f }, { kChorusII, 1.f } } },
        { "sysex",         { { kSettingMidiSysEx, 1.f } } },
        { "eteint",        { { kPower, 0.f } } },
        { "volume-accord", { { kMasterVol, 1.f }, { kTuning, 0.4f } } } };
    for (int model = r.first; model <= r.last; ++model)
        for (auto& c : cases)
            r.play("fonction " + juce::String(model ? "106 " : "60 ") + c.name, 4.0, [&](auto& q) { factory(q, model, 5); for (auto& v : c.values) set(q, v.first, v.second); }, tune, false);
    for (int model = r.first; model <= r.last; ++model)
        r.play("etat " + juce::String(model ? "106" : "60"), 4.0, [=](auto& q)
        {
            juce::MemoryBlock state; { KR106AudioProcessor a; factory(a, model, 21); set(a, kVcfFreq, 0.41f); set(a, kArpeggio, 1.f); a.getStateInformation(state); }
            q.setStateInformation(state.getData(), (int) state.getSize());
        }, tune, false);

    std::fclose(r.text);
    std::printf("%d passages en %.0f s\n", r.passages, (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0);
    return 0;
}
