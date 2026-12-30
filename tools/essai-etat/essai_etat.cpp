// Rouvrir un projet doit redonner exactement les reglages enregistres, en mode 60 comme en mode 106.
// Joue le PROCESSEUR COMPLET du plugin, sans fenetre ni son. Code de sortie : 0 si tout passe, 1 sinon.
//
// Usage : essai_etat
#include "PluginProcessor.h"
#include <atomic>
#include <cmath>
#include <cstdio>
#include <memory>
#include <thread>
#include <vector>

using P = KR106AudioProcessor;
using Values = std::vector<float>;
static constexpr double kRate = 48000.0;
static int gChecks = 0, gFailures = 0;

static void set(P& p, int i, float v) { auto* q = p.getParam(i); q->setValueNotifyingHost(q->convertTo0to1(v)); }
static float get(P& p, int i) { auto* q = p.getParam(i); return q->convertFrom0to1(q->getValue()); }
static void prepare(P& p) { p.setRateAndBufferSizeDetails(kRate, 256); p.prepareToPlay(kRate, 256); }
static void run(P& p, int blocks = 4)
{
    juce::AudioBuffer<float> b(2, 256); juce::MidiBuffer m;
    for (int i = 0; i < blocks; ++i) { b.clear(); m.clear(); p.processBlock(b, m); }
}
static Values all(P& p) { Values v; for (int i = 0; i < kNumParams; ++i) v.push_back(get(p, i)); return v; }
static juce::MemoryBlock save(P& p) { juce::MemoryBlock s; p.getStateInformation(s); return s; }
static void load(P& p, const juce::MemoryBlock& s) { p.setStateInformation(s.getData(), (int) s.getSize()); }

static void check(bool ok, const juce::String& what)
{
    ++gChecks; if (ok) return;
    if (++gFailures <= 25) std::printf("ECHEC  %s\n", what.toRawUTF8());
}
static void same(P& p, const Values& want, const juce::String& what)
{
    juce::String diff; const auto now = all(p);
    for (int i = 0; i < kNumParams; ++i)
        if (std::abs(now[(size_t) i] - want[(size_t) i]) > 1e-5f)
            diff << "  " << p.getParam(i)->getName(32) << " " << juce::String(want[(size_t) i], 4) << " -> " << juce::String(now[(size_t) i], 4);
    check(diff.isEmpty(), what + diff);
}
static void section(const char* name) { static int c = 0, f = 0; if (name) std::printf("%-58s %5d verifications, %d echecs\n", name, gChecks - c, gFailures - f); c = gChecks; f = gFailures; }

// Une instance reglee puis enregistree, comme un projet
static juce::MemoryBlock project(float mode, float hpf, float vcf, Values& want)
{
    P p; prepare(p); set(p, kAdsrMode, mode); run(p); set(p, kHpfFreq, hpf); set(p, kVcfFreq, vcf); run(p);
    want = all(p); return save(p);
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    section(nullptr);
    const char* orders[] = { "etat puis demarrage", "demarrage puis etat", "etat, demarrage, etat" };

    // 1. Rouvrir trois fois de suite, dans les trois ordres possibles selon le logiciel hote
    for (float mode : { 0.f, 1.f }) for (float hpf : { 0.f, 1.f, 2.f, 3.f }) for (float vcf : { 0.f, 0.1f, 0.5f, 0.9f, 1.f }) for (int order = 0; order < 3; ++order)
    {
        Values want; auto s = project(mode, hpf, vcf, want);
        for (int n = 1; n <= 3; ++n)
        {
            P p;
            if (order != 0 && order != 2) { prepare(p); run(p); }
            load(p, s);
            if (order != 1) prepare(p);
            if (order == 2) load(p, s);
            run(p);
            same(p, want, juce::String(mode > 0.5f ? "106" : "60") + ", " + orders[order] + ", reouverture " + juce::String(n) + " :");
            check(!p.mInitialDefault, "le nom du son est remplace par Default apres la reouverture");
            s = save(p);
        }
    }
    section("1. Reouvertures (modes, HPF, VCF, ordres)");

    // 2. Tous les sons d'usine des deux modeles
    for (float mode : { 0.f, 1.f })
    {
        P a; prepare(a); set(a, kAdsrMode, mode); run(a);
        for (int i = 0; i < 128; ++i)
        {
            a.setCurrentProgram(i); run(a, 2); const auto want = all(a); const auto s = save(a);
            P p; load(p, s); prepare(p); run(p, 2);
            same(p, want, juce::String(mode > 0.5f ? "106" : "60") + ", son " + juce::String(i) + " :");
            check(p.getCurrentProgram() == i && (p.mDSP.mSynthModel == kr106::kJ106) == (mode > 0.5f), "mauvais son ou mauvais modele apres la reouverture");
        }
    }
    section("2. Les 256 sons d'usine rouverts");

    // 3. L'interrupteur 60/106 convertit toujours VCF FREQ et HPF, une seule fois, projet rouvert ou non.
    //    Les valeurs sont ecrites pour etre comparees entre deux versions du plugin.
    for (float from : { 0.f, 1.f }) for (float hpf : { 0.f, 1.f, 2.f, 3.f }) for (float vcf : { 0.2f, 0.5f, 0.8f })
    {
        P a; prepare(a); set(a, kAdsrMode, from); run(a); set(a, kHpfFreq, hpf); set(a, kVcfFreq, vcf); run(a);
        const auto before = all(a); const auto s = save(a);
        set(a, kAdsrMode, 1.f - from); run(a); const auto direct = all(a);
        std::printf("bascule %s hpf %.0f vcf %.1f -> hpf %.0f vcf %.6f\n", from > 0.5f ? "106>60" : "60>106", hpf, vcf, direct[kHpfFreq], direct[kVcfFreq]);
        check(std::abs(direct[kVcfFreq] - before[kVcfFreq]) > 1e-3f, "la bascule ne convertit plus VCF FREQ");
        P p; load(p, s); prepare(p); run(p); set(p, kAdsrMode, 1.f - from); run(p);
        same(p, direct, "bascule apres reouverture :");
    }
    section("3. Interrupteur 60/106, avant et apres reouverture");

    // 4. Etat charge dans une instance qui tourne deja dans l'autre mode (annuler, changer de preset d'hote)
    for (float mode : { 0.f, 1.f }) for (float hpf : { 0.f, 1.f, 2.f, 3.f })
    {
        Values want; const auto s = project(mode, hpf, 0.5f, want);
        P p; prepare(p); set(p, kAdsrMode, 1.f - mode); run(p); load(p, s); run(p);
        same(p, want, "charge par-dessus l'autre mode :");
    }
    section("4. Etat charge par-dessus l'autre mode");

    // 5. Le meme, pendant que le son tourne dans un autre fil
    {
        Values w60, w106; const auto s60 = project(0.f, 1.f, 0.5f, w60); const auto s106 = project(1.f, 1.f, 0.5f, w106);
        P p; prepare(p); std::atomic<bool> stop { false }; std::atomic<int> blocks { 0 };
        std::thread audio([&] { while (!stop) { run(p, 1); ++blocks; } });
        for (int i = 0; i < 1500; ++i)
        {
            const bool j60 = i % 2 == 0; load(p, j60 ? s60 : s106);
            for (const int seen = blocks; blocks < seen + 3;) std::this_thread::yield();
            same(p, j60 ? w60 : w106, "charge pendant le son :");
        }
        stop = true; audio.join();
    }
    section("5. 1500 chargements pendant que le son tourne");

    // 6. Etat ancien, enregistre avant l'existence de l'interrupteur : le mode en place ne bouge pas
    for (float mode : { 0.f, 1.f })
    {
        juce::MemoryBlock s; { juce::MemoryOutputStream o(s, false); P d; o.writeInt(kAdsrMode); for (int i = 0; i < kAdsrMode; ++i) o.writeFloat(i == kVcfFreq ? 0.5f : i == kHpfFreq ? 1.f : get(d, i)); }
        P p; prepare(p); set(p, kAdsrMode, mode); run(p); load(p, s); run(p);
        check(get(p, kAdsrMode) == mode && std::abs(get(p, kVcfFreq) - 0.5f) < 1e-5f && get(p, kHpfFreq) == 1.f, "etat ancien mal relu");
    }
    section("6. Etats anciens, sans l'interrupteur");

    // 7. Interrupteur bascule sans aucun bloc audio (bypass, moteur arrete), puis projet enregistre et rouvert :
    //    memes valeurs que si le son avait tourne, dans le projet rouvert comme dans l'instance de depart
    for (float from : { 0.f, 1.f }) for (float hpf : { 0.f, 1.f, 2.f, 3.f }) for (float vcf : { 0.2f, 0.5f, 0.8f }) for (int reopened = 0; reopened < 2; ++reopened)
    {
        Values want; const auto s = project(from, hpf, vcf, want); juce::MemoryBlock muted;
        auto open = [](const juce::MemoryBlock& m, bool sound) { auto p = std::make_unique<P>(); load(*p, m); prepare(*p); if (sound) run(*p); return p; };
        { auto a = open(s, true); set(*a, kAdsrMode, 1.f - from); run(*a); want = all(*a); }
        {
            auto a = open(s, reopened == 0); // 1 : bascule juste apres l'ouverture
            set(*a, kAdsrMode, 1.f - from); muted = save(*a);
            same(*open(muted, true), want, "bascule sans son, enregistre, rouvert :");
            run(*a); same(*a, want, "bascule sans son, puis le son repart :");
        }
        auto c = open(s, true); const auto before = all(*c);
        set(*c, kAdsrMode, 1.f - from); set(*c, kAdsrMode, from);
        same(*open(save(*c), true), before, "aller-retour sans son :");
    }
    section("7. Bascule sans son, puis enregistrement");

    std::printf("TOTAL %d verifications, %d echecs\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
