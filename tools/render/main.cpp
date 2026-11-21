// Captures PNG de la fenetre reelle de Patina (meme code que le plugin), pour le controle et la notice.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"
using namespace juce;

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    const String out = argc > 1 ? argv[1] : ".";
    PatinaProcessor proc;
    proc.prepareToPlay (48000.0, 256);
    std::unique_ptr<AudioProcessorEditor> ed (proc.createEditor());
    auto* pe = static_cast<PatinaEditor*> (ed.get());
    std::printf ("taille par defaut : %d x %d, latence %d\n", ed->getWidth(), ed->getHeight(), proc.getLatencySamples());

    auto pump = [] (int n) { for (int i = 0; i < n; ++i) MessageManager::getInstance()->runDispatchLoopUntil (35); };
    auto set = [&] (const char* id, float v) { proc.setParam (id, v); };
    auto run = [&] (int blocks, float amp)
    {
        AudioBuffer<float> b (2, 256); MidiBuffer m; double ph = 0; Random rnd (3);
        for (int i = 0; i < blocks; ++i)
        {
            for (int s = 0; s < 256; ++s, ph += 2 * MathConstants<double>::pi * 110.0 / 48000.0)
            {
                const float v = (float) (amp * (std::sin (ph) + 0.5 * std::sin (ph * 1.5)) + amp * 0.3 * (rnd.nextFloat() - 0.5f));
                b.setSample (0, s, v); b.setSample (1, s, v * 0.9f);
            }
            proc.processBlock (b, m);
        }
    };
    auto save = [&] (const String& name, float scale)
    {
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
        File f (out + "/" + name + ".png"); f.deleteFile();
        FileOutputStream os (f); PNGImageFormat().writeImageToStream (img, os);
        std::printf ("%s (%d x %d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    };
    auto state = [&] (int preset, const String& status)
    {
        proc.setCurrentProgram (preset);
        run (200, 0.15f); pump (14);
        pe->flash (status, status.isNotEmpty() ? 60.0 : 0.0);
        pe->settleForCapture();
        pump (4);
    };

    pe->forceRenderScale (2.0f);
    state (0, {});                                   save ("pt_default", 2.0f);
    state (3, {});                                   save ("pt_vhs", 2.0f);
    state (4, "Distort  45 %");                      save ("pt_status", 2.0f);
    set ("digitalOn", 0.0f); set ("spaceOn", 0.0f);  state (5, {}); set ("digitalOn", 0.0f); run (40, 0.15f); pump (12); pe->settleForCapture(); pump (2); save ("pt_off", 2.0f);
    for (int g : { 25, 50 }) { pe->setGlowPercent (g); state (0, {}); save ("pt_glow_" + String (g), 2.0f); }
    pe->setGlowPercent (100);

    {
        std::function<void (const PopupMenu&, int)> dump = [&] (const PopupMenu& m, int depth)
        {
            for (PopupMenu::MenuItemIterator it (m); it.next();)
            {
                auto& i = it.getItem();
                std::printf ("%*s%s%s%s\n", depth * 2, "", i.isSeparator ? "----" : i.text.toRawUTF8(), i.isTicked ? "  [x]" : "", i.subMenu ? "  >" : "");
                if (i.subMenu && depth < 1) dump (*i.subMenu, depth + 1);
            }
        };
        dump (pe->buildContextMenu (-1), 0);
        std::printf ("== menu d'une commande ==\n");
        dump (pe->buildContextMenu (2), 0);
    }
    ed.reset();
    return 0;
}
