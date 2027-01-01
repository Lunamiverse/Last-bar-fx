#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
// Identidad INSANE: carcasa fotografica (salida de tools/art/build_metal.py, a partir de la maqueta),
// tipografia y pinceles de neon. Las imagenes se cargan una vez por proceso.
//==============================================================================
namespace insane::art
{
    constexpr int baseW = 1536, baseH = 928;               // lienzo = pixeles de la maqueta, sin la franja de arriba ni la mesa

    const juce::Colour lime (0xffaef03c), green (0xff62ee1c), pink (0xffff5ae0), magenta (0xffff2bd6), violet (0xffa04dff),
                       blue (0xff3d5cff), cyan (0xff35e0ff), mint (0xff6dffb0), text (0xfff3f0ff), dim (0xff9a94ab), faint (0xff5d5770),
                       ink (0xff040307), glassC (0xff0a080f), lineC (0xff3a3348), rimC (0xff5c5a60), red (0xffff3d55);

    const juce::Image& shell();                             // carcasa (2x)
    juce::Image plate (int w, int h);                       // carcasa a ese tamano exacto, transparente fuera de la silueta
    enum class Lamp { bars, gear, select, apply, star, logo, edgeGreen, edgePink };
    const juce::Image& lamp (Lamp);                         // pieza de luz suelta (alfa = luz)
    juce::Rectangle<float> lampArea (Lamp);                 // donde va, en el lienzo base
    // Los colores de cada efecto: su casilla, sus zonas, su curva y su cadena usan siempre estos.
    struct FxColours { juce::Colour a, b; };                // b = a si es de un solo color
    FxColours fxColours (const juce::String& fxId);
    // casilla de efecto: el marco (encendido / apagado) es el de la maqueta, estirado por el centro y tenido con su color
    void drawTile (juce::Graphics&, juce::Rectangle<float>, bool lit, float alpha, juce::Colour = green);
    void drawKnob (juce::Graphics&, juce::Point<float> centre, float radius);                                    // cuerpo fotografico; radius = canto exterior del aro
    void drawTitle (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Colour, float glow = 1.0f);  // letrero a brocha, pegado a la izquierda
    void drawFxIcon (juce::Graphics&, const juce::String& fxId, juce::Rectangle<float>, juce::Colour core, juce::Colour halo, float glow);

    juce::Font font (float height, bool bold = true, float kern = 0.04f);
    void drawLamp (juce::Graphics&, Lamp, float alpha);
    void drawScratches (juce::Graphics&, juce::Rectangle<float> area, float alpha);      // rayones del cristal, encima de lo vivo; area en el lienzo base
    void drawLogoTips (juce::Graphics&);
    void dimLogo (juce::Graphics&, float amount);          // 0 = encendido, 1 = letras apagadas

    // texto / trazo con halo de neon (el halo es una capa difusa, no una sombra dura)
    void neonText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Colour, juce::Justification, float glow = 0.35f);
    void neonPath (juce::Graphics&, const juce::Path&, juce::Colour core, juce::Colour halo, float width, float glow = 1.0f);
    void neonRect (juce::Graphics&, juce::Rectangle<float>, float radius, juce::Colour core, juce::Colour halo, float width, float glow = 1.0f);
    // vidrio negro con borde de luz
    void glass (juce::Graphics&, juce::Rectangle<float>, float radius, juce::Colour edge, float fillAlpha = 1.0f);
    // lineas de barrido del tubo
    void scanlines (juce::Graphics&, juce::Rectangle<float>, float alpha);

    void drawIcon (juce::Graphics&, const juce::String& name, juce::Rectangle<float>, juce::Colour);
}
