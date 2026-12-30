// Mesure de l'affichage (etape 2 du plan, puis critere 5).
// Ouvre l'interface hors ecran aux quatre tailles, enregistre une image de chacune,
// puis chronometre N dessins de la fenetre complete.
//
// Usage : mesure_affichage <dossier de sortie> [N, 300 par defaut]
//
// Deux moteurs de dessin sont mesures :
//   natif    : celui de JUCE 8 sous Windows (Direct2D), donc celui que l'on voit : c'est lui
//              qui decide pour le critere 5. A la fin de chaque dessin hors ecran, JUCE recopie
//              toute l'image en memoire (10 a 25 ms, bien plus que le dessin ; la vraie fenetre
//              ne le fait pas). On enchaine donc un tour entier de dessins dans UN seul contexte,
//              puis on retire le cout d'une recopie, mesure a part.
//   logiciel : tout par le processeur, donne pour information.
// Les trois mesures alternent par tours, et la mediane ecarte les a-coups du PC.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cstdio>
#include <memory>
#include <vector>

static juce::Image draw(juce::Component& c, juce::Image img)
{
    juce::Graphics g(img);
    c.paintEntireComponent(g, true);
    return img;
}

template <typename Fn>
static void timeInto(std::vector<double>& ms, int n, Fn&& once)
{
    for (int i = 0; i < 5; ++i) once(); // mise en route : images et polices en memoire
    for (int i = 0; i < n; ++i)
    {
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        once();
        ms.push_back(juce::Time::getMillisecondCounterHiRes() - t0);
    }
}

static double median(std::vector<double> v)
{
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

int main(int argc, char** argv)
{
    if (argc < 2) { std::puts("Usage : mesure_affichage <dossier de sortie> [N]"); return 2; }
    const juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(argv[1]));
    const int n = argc > 2 ? juce::jmax(1, std::atoi(argv[2])) : 300;
    if (!out.createDirectory()) { std::puts("Dossier de sortie impossible a creer"); return 1; }

    juce::ScopedJuceInitialiser_GUI gui;
    KR106AudioProcessor proc;
    std::printf("taille;largeur;hauteur;dessins;natif_ms;natif_min_ms;natif_max_ms;relecture_ms;logiciel_ms\n");

    for (float scale : { 1.f, 1.5f, 2.f, 3.f })
    {
        proc.mUIScale = scale;
        std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
        const int pct = juce::roundToInt(scale * 100);

        auto img = draw(*ed, juce::Image(juce::Image::RGB, ed->getWidth(), ed->getHeight(), true, juce::SoftwareImageType()));
        auto file = out.getChildFile("interface-" + juce::String(pct) + ".png");
        file.deleteFile();
        juce::FileOutputStream os(file);
        if (!os.openedOk() || !juce::PNGImageFormat().writeImageToStream(img, os)) { std::puts("Image non enregistree"); return 1; }

        constexpr int kRounds = 5;
        const int perRound = juce::jmax(1, n / kRounds);
        const int w = ed->getWidth(), h = ed->getHeight();
        juce::Image nat(juce::Image::RGB, w, h, true, juce::NativeImageType());
        juce::Image soft(juce::Image::RGB, w, h, true, juce::SoftwareImageType());
        std::vector<double> full, readback, software;
        for (int r = 0; r < kRounds; ++r)
        {
            draw(*ed, nat); // mise en route
            (void)nat.getPixelAt(0, 0);
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            {
                juce::Graphics g(nat);
                for (int i = 0; i < perRound; ++i)
                {
                    juce::Graphics::ScopedSaveState save(g);
                    ed->paintEntireComponent(g, true);
                }
            }
            (void)nat.getPixelAt(0, 0);
            full.push_back(juce::Time::getMillisecondCounterHiRes() - t0);
            timeInto(readback, 10, [&] {
                { juce::Graphics g(nat); g.fillRect(0, 0, 1, 1); }
                (void)nat.getPixelAt(0, 0);
            });
            timeInto(software, perRound, [&] { draw(*ed, soft); });
        }
        const double relecture = median(readback), logiciel = median(software);
        for (auto& t : full) t = (t - relecture) / perRound;
        const auto range = std::minmax_element(full.begin(), full.end());
        std::printf("%d;%d;%d;%d;%.3f;%.3f;%.3f;%.3f;%.3f\n", pct, w, h, perRound * kRounds,
                    median(full), *range.first, *range.second, relecture, logiciel);
        std::fflush(stdout);
        proc.editorBeingDeleted(ed.get());
    }
    return 0;
}
