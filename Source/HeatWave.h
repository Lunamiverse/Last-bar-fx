#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

//==============================================================================
// El sonido como luz: dibuja una onda de calor volumetrica a partir de datos REALES del audio.
//
// Entrada, por columna: altura (pico de la voz), color (brillo espectral: graves 0 .. agudos 1).
// Todo ocurre en la CPU sobre una imagen pequena que luego se amplia: la luz es difusa, asi que no se
// pierde nada, no hace falta OpenGL y cuesta ~1-2 ms por cuadro.
//==============================================================================
class HeatWave
{
public:
    struct Column { float h = 0, bright = 0.3f, sharp = 0; };          // h: 0..1 de media pantalla; sharp: 1 = sin fundir (donde actua un efecto se ve cada golpe)

    void setSize (int w, int h);
    int width() const { return W; }
    std::vector<Column> cols;                                 // tamano = width()

    int soft = 0;                                             // de lejos, las silabas se funden en cuerpos de luz (radio en columnas)

    // golpe de un transiente real: chispas en esa columna
    void burst (float col, float height, float bright, int n);
    // t en segundos; head = columna del cabezal (-1 = parado); live = nivel actual 0..1; flash = transiente 0..1
    const juce::Image& render (double t, float dt, float head, float live, float flash);
    bool hasSparks() const { return ! sparks.empty(); }

    // color de la paleta para otros dibujos (linea de tiempo, medidores). depth 0..1, bright 0..1
    static juce::Colour colour (float depth, float bright);

private:
    struct Spark { float x, y, vx, vy, life, max, bright, size; };
    int W = 0, H = 0;
    std::vector<float> hs, br, tmp, rgb, small, small2;
    std::vector<Spark> sparks;
    juce::Random rnd;
    juce::Image img;
};

// Cinta de luz de la pantallita: la forma y el grosor vienen del audio (o de la voz elegida, en reposo)
class HeatRibbon
{
public:
    void setSize (int w, int h);
    std::vector<float> shape;                                 // -1..1, cualquier cantidad de puntos
    const juce::Image& render (double t, float thickness);
private:
    int W = 0, H = 0;
    std::vector<float> cur;
    juce::Image img;
};
