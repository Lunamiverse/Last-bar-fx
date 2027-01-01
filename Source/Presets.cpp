#include "Presets.h"
#include "ParamSpec.h"

//==============================================================================
TailPreset::TailPreset()
{
    for (auto& p : paramSpecs())
        if (p.inPreset) v[p.id] = p.def;
}

float TailPreset::get (const char* id) const
{
    auto it = v.find (id);
    if (it != v.end()) return it->second;
    if (auto* s = findSpec (id)) return s->def;
    return 0.0f;
}

juce::StringArray TailPreset::effectTypes() const
{
    juce::StringArray t;
    if (get ("echoFb") > 0.05f)                                      t.add ("Delay");
    if (get ("revMix") > 0.25f)                                      t.add ("Reverb");
    if (get ("reverse") > 0.5f)                                      t.add ("Reverse");
    if (get ("stutMs") > 0.5f && get ("stutReps") > 1.5f)            t.add ("Stutter");
    if (get ("pitchStart") != 0 || get ("pitchEnd") != 0 || get ("formant") != 0) t.add ("Pitch");
    if (get ("harm1Mix") > 0.05f || get ("harm2Mix") > 0.05f)        t.add (juce::String::fromUTF8 ("Armonía"));
    if (get ("drive") > 0.35f || get ("comp") > 0.4f)                t.add (juce::String::fromUTF8 ("Distorsión"));
    if (get ("crush") > 0.05f || ((int) get ("filtType") == 3 && get ("cutStart") < 2500)) t.add ("Lo-Fi");
    if (get ("width") > 1.25f || get ("chorus") > 0.2f || get ("pingpong") > 0.5f) t.add (juce::String::fromUTF8 ("Estéreo"));
    if (get ("ringHz") > 0.5f || get ("freeze") > 0.5f)              t.add ("Especial");
    return t;
}

juce::String TailPreset::autoDescription() const
{
    if (description.isNotEmpty()) return description;
    return effectTypes().joinIntoString (" + ") + juce::String::fromUTF8 (" · cola de ") + juce::String (get ("tailSec"), 1) + " s";
}

juce::ValueTree TailPreset::toValueTree() const
{
    juce::ValueTree t ("Preset");
    t.setProperty ("name", name, nullptr);
    t.setProperty ("family", family, nullptr);
    t.setProperty ("description", description, nullptr);
    t.setProperty ("genres", genres.joinIntoString (","), nullptr);
    t.setProperty ("position", (int) position, nullptr);
    for (auto& [id, val] : v)
        t.setProperty (juce::Identifier (id), val, nullptr);
    return t;
}

TailPreset TailPreset::fromValueTree (const juce::ValueTree& t)
{
    TailPreset p;
    p.name = t.getProperty ("name").toString();
    p.family = t.getProperty ("family").toString();
    p.description = t.getProperty ("description").toString();
    p.genres.addTokens (t.getProperty ("genres").toString(), ",", "");
    p.genres.removeEmptyStrings();
    p.position = (PhrasePos) (int) t.getProperty ("position", 2);
    for (auto& [id, val] : p.v)
        if (t.hasProperty (juce::Identifier (id)))
            val = (float) t.getProperty (juce::Identifier (id));
    return p;
}

namespace
{
    TailPreset P (const char* name, const char* family)
    {
        TailPreset p;
        p.name = juce::String::fromUTF8 (name);
        p.family = juce::String::fromUTF8 (family);
        return p;
    }

    // Indices de sync: 1=1/16 2=1/8 3=1/8. 4=1/4 5=1/4. 6=1/2 7=1/8T
    std::vector<TailPreset> build()
    {
        std::vector<TailPreset> v;
        auto add = [&v] (const TailPreset& p) { v.push_back (p); };

        // =====================================================================
        // LAST PHRASE FX por genero (lista de chaddy #01-30 + bancos GENRE DNA)
        // =====================================================================
        // ---- TRAP / MELODIC TRAP ----
        add (P ("Space Out", "Reverb").gen ("Trap, Melodic Trap").desc ("La ultima palabra se expande con una reverb espacial enorme.")
                .rev (0.95f, 0.8f, 0.3f, 35).echo (3, 0.3f, true).etone (6000).wide (1.8f).tail (7.0f));
        add (P ("Travis Bounce", "Stutter").gen ("Trap, Melodic Trap").desc ("Repeticiones ritmicas a 1/8 que suben de tono.")
                .stutS (2, 6).pitch (0, 7).echo (2, 0.5f, true).etone (7000, 0.3f).rev (0.6f, 0.2f).tail (3.5f));
        add (P ("Alien Ending", "Raro").gen ("Trap, Melodic Trap, Experimental").desc ("Formantes desplazados + ring mod: caracter alienigena.")
                .form (6).harm (7, 0.35f).ring (330).filt (3, 900, 2800, 1.6f).echo (2, 0.35f, true).tail (3.5f));
        add (P ("Dark Echo", "Ecos").gen ("Trap, Drill").desc ("Ecos oscuros con una octava grave debajo.")
                .harm (-12, 0.6f).echo (3, 0.55f).etone (1800, 0.1f).filt (1, 2400, 700).rev (0.7f, 0.2f, 0.8f).tail (5.0f));
        add (P ("Demon Voice", "Pitch").gen ("Trap, Drill, Experimental").desc ("Se duplica con una voz grave, formantes bajos y saturada.")
                .harm (-12, 0.9f).harm2v (-19, 0.4f).form (-5).dirt (0.45f).comp (0.4f).rev (0.6f, 0.25f, 0.7f).tail (3.0f));
        add (P ("Angelic Tail", "Armonia").gen ("Trap, Melodic Trap, R&B").desc ("Armonia aguda (octava + quinta) celestial al terminar.")
                .harm (12, 0.5f).harm2v (7, 0.45f).chor (0.4f).rev (0.92f, 0.7f, 0.15f, 40).filt (2, 280, 280).wide (1.7f).tail (6.0f));
        add (P ("Reverse Suck", "Reverse").gen ("Trap, Hyperpop").desc ("La ultima silaba invertida: succion hacia atras.")
                .rvs().stut (220, 1).rev (0.85f, 0.55f).filt (2, 120, 900).tail (2.2f));
        add (P ("Stereo Explosion", "Espacio").gen ("Trap, Melodic Trap, Pop").desc ("Empieza en el centro y termina abierta en estereo.")
                .open (0.0f, 2.0f).chor (0.5f).echo (2, 0.4f, true).rev (0.8f, 0.4f).tail (4.0f));
        add (P ("Delay Throw", "Ecos").gen ("Trap, Dembow, Hip-Hop").desc ("El clasico throw a 1/4: la palabra rebota y se va.")
                .echo (4, 0.5f).etone (5500, 0.15f).filt (2, 300, 300).rev (0.5f, 0.12f).tail (3.5f));
        add (P ("Pitch Drop", "Pitch").gen ("Trap").desc ("La voz cae una octava manteniendo la duracion.")
                .pitch (0, -12).rev (0.6f, 0.25f).echo (4, 0.25f).tail (2.5f));
        add (P ("Shimmer Tail", "Reverb").gen ("Melodic Trap, R&B").desc ("Reverb con octava arriba que brilla y flota.")
                .harm (12, 0.45f).rev (0.95f, 0.8f, 0.1f, 30).filt (2, 400, 900).chor (0.3f).tail (6.5f));
        add (P ("Harmonizer", "Armonia").gen ("Melodic Trap, R&B").desc ("Tercera y quinta arriba: coro instantaneo.")
                .harm (4, 0.55f).harm2v (7, 0.5f).chor (0.25f).rev (0.6f, 0.3f).wide (1.4f).tail (3.5f));
        add (P ("Emotional Bloom", "Espacio").gen ("Melodic Trap, R&B, Alternative R&B").desc ("Reverb y chorus que se abren poco a poco.")
                .chor (0.6f).rev (0.9f, 0.7f, 0.35f, 50).open (1.0f, 1.8f).filt (1, 2500, 12000).tail (6.0f));

        // ---- DRILL / UK / NY ----
        add (P ("Drill Stutter", "Stutter").gen ("Drill, UK Drill, NY Drill").desc ("La ultima silaba cortada en repeticiones rapidas.")
                .stut (60, 8).echo (1, 0.15f).tail (1.6f));
        add (P ("Grime Punch", "Distorsion").gen ("Drill, UK Drill").desc ("Saturacion y compresion agresiva al final.")
                .dirt (0.75f).comp (0.85f).filt (2, 160, 160).echo (4, 0.2f).tail (1.8f));
        add (P ("Low-End Voice", "Pitch").gen ("Drill, UK Drill, NY Drill").desc ("La palabra baja de tono y gana peso.")
                .pitch (-3, -12).form (-3).filt (1, 5000, 2000).dirt (0.25f).tail (2.5f));
        add (P ("Metallic Throw", "Ecos").gen ("Drill, NY Drill").desc ("Rebote con eco metalico (ring mod + resonancia).")
                .ring (700).filt (3, 2200, 2200, 3.0f).echo (4, 0.5f, true).etone (9000, 0.05f).tail (3.5f));
        add (P ("Frozen Ending", "Reverb").gen ("Drill, UK Drill, Trap").desc ("La ultima silaba se congela suspendida en el aire.")
                .stut (160, 1).rev (0.97f, 0.85f, 0.25f, 10).frz().tail (7.0f));
        add (P ("Distorted Throw", "Distorsion").gen ("Drill, NY Drill").desc ("Throw saturado y filtrado, oscuro y agresivo.")
                .dirt (0.65f).echo (3, 0.5f).etone (3000, 0.1f).filt (3, 1600, 900, 1.2f).tail (3.0f));
        add (P ("UK Slide", "Pitch").gen ("UK Drill").desc ("Caida de tono deslizante tipo 808 slide.")
                .pitch (0, -7).echo (2, 0.3f).etone (4000).tail (2.5f));
        add (P ("NY Bounce", "Stutter").gen ("NY Drill").desc ("Stutter a 1/16 sincronizado con rebote estereo.")
                .stutS (1, 4).echo (2, 0.35f, true).tail (2.2f));

        // ---- HIP-HOP / BOOM BAP ----
        add (P ("Classic Tape Throw", "Ecos").gen ("Hip-Hop, Boom Bap").desc ("Eco de cinta: saturado, oscuro y con wow.")
                .echo (4, 0.5f).etone (3500, 0.45f).dirt (0.25f).filt (1, 7000, 3500).tail (4.0f));
        add (P ("Radio Punch", "Lo-Fi").gen ("Hip-Hop, Boom Bap").desc ("Textura de radio vieja con punch.")
                .filt (3, 1500, 1500, 1.8f).dirt (0.55f, 0.2f).comp (0.5f).echo (2, 0.2f).tail (2.0f));
        add (P ("Vocal Double Impact", "Armonia").gen ("Hip-Hop, Boom Bap").desc ("Doble voz ligeramente desafinada que refuerza la rima.")
                .harm (0.15f, 0.8f).harm2v (-0.15f, 0.8f).chor (0.2f).echoT (35, 0.05f).wide (1.6f).tail (1.6f));
        add (P ("Reverse Word", "Reverse").gen ("Hip-Hop, Boom Bap").desc ("La palabra aparece invertida despues de la original.")
                .rvs().rev (0.5f, 0.2f).tail (2.5f));
        add (P ("Distorted Punchline", "Distorsion").gen ("Hip-Hop, Drill").desc ("Distorsion fuerte solo en el remate.")
                .dirt (0.9f).comp (0.6f).filt (2, 220, 220).echo (4, 0.3f).etone (4000).tail (2.5f));
        add (P ("Classic Echo", "Ecos").gen ("Hip-Hop, Boom Bap").desc ("Eco limpio a 1/8 con punto, estilo 90s.")
                .echo (3, 0.45f).etone (6500, 0.1f).rev (0.4f, 0.12f).tail (3.5f));

        // ---- R&B / ALTERNATIVE R&B / SOUL ----
        add (P ("Velvet Harmony", "Armonia").gen ("R&B, Alternative R&B, Soul").desc ("Armonias suaves (tercera y quinta) con terciopelo.")
                .harm (4, 0.45f).harm2v (7, 0.35f).chor (0.35f).rev (0.75f, 0.45f, 0.55f).tail (4.0f));
        add (P ("Soulful Pitch Fall", "Pitch").gen ("R&B, Soul").desc ("La voz cae suavemente de tono al terminar.")
                .pitch (0, -5).rev (0.7f, 0.4f).echo (4, 0.25f).etone (5000).tail (3.0f));
        add (P ("Dreamy Delay", "Ecos").gen ("R&B, Alternative R&B").desc ("Ecos suaves y difusos que se mezclan con la voz.")
                .echo (3, 0.55f, true).etone (3500, 0.4f).chor (0.45f).rev (0.85f, 0.5f, 0.6f).tail (6.0f));
        add (P ("Heavenly Stack", "Armonia").gen ("R&B, Soul, Melodic Trap").desc ("Capas en varias octavas, arriba y abajo.")
                .harm (12, 0.5f).harm2v (-12, 0.45f).chor (0.35f).rev (0.93f, 0.65f, 0.25f).wide (1.8f).tail (6.0f));
        add (P ("Velvet Tail", "Reverb").gen ("R&B, Alternative R&B").desc ("Cola de reverb calida y oscura.")
                .rev (0.85f, 0.6f, 0.7f, 45).chor (0.25f).tail (5.0f));
        add (P ("Shimmer Reverb", "Reverb").gen ("R&B, Pop").desc ("Reverb brillante con octava que asciende.")
                .harm (12, 0.4f).harm2v (24, 0.2f).rev (0.96f, 0.8f, 0.1f).filt (2, 500, 500).tail (6.5f));
        add (P ("Soul Plate", "Reverb").gen ("Soul").desc ("Plate vintage corto y brillante.")
                .rev (0.55f, 0.5f, 0.15f, 15).filt (2, 300, 300).tail (3.0f));
        add (P ("Gospel Stack", "Armonia").gen ("Soul").desc ("Coro de armonias abiertas (tercera, quinta) con sala.")
                .harm (3, 0.45f).harm2v (7, 0.45f).chor (0.3f).rev (0.8f, 0.45f, 0.4f).wide (1.6f).tail (4.5f));

        // ---- REGGAETON / LATIN TRAP / DEMBOW ----
        add (P ("Perreo Bounce", "Ecos").gen ("Reggaetón, Latin Trap, Dembow").desc ("La palabra rebota en 1/8 con punto, patron sincopado.")
                .echo (3, 0.5f, true).etone (6000, 0.1f).filt (2, 250, 250).rev (0.4f, 0.15f).tail (3.5f));
        add (P ("Pitch Up Ending", "Pitch").gen ("Reggaetón, Dembow").desc ("La ultima silaba sube de tono progresivamente.")
                .stut (240, 1).pitch (0, 12).rev (0.6f, 0.3f).tail (2.2f));
        add (P ("Vocal Chop Latin", "Stutter").gen ("Reggaetón, Latin Trap, Dembow").desc ("Cortes vocales ritmicos a 1/16 del tempo.")
                .stutS (1, 6).echo (2, 0.3f, true).filt (3, 1600, 1600, 1.1f).tail (2.5f));
        add (P ("Wide Reggaeton Tail", "Espacio").gen ("Reggaetón, Latin Trap").desc ("Delay ping-pong y reverb estereo amplia.")
                .echo (2, 0.45f, true).etone (6000, 0.2f).rev (0.8f, 0.45f).wide (1.8f).tail (4.5f));
        add (P ("Ping Pong Echo", "Ecos").gen ("Reggaetón, Latin Trap").desc ("Eco izquierda-derecha a 1/8.")
                .echo (2, 0.5f, true).etone (8000, 0.1f).tail (3.5f));
        add (P ("Pitch Fall", "Pitch").gen ("Reggaetón, Dembow").desc ("Caida de tono corta al final de la frase.")
                .pitch (0, -7).echo (3, 0.3f, true).tail (2.5f));
        add (P ("Impact Tail", "Distorsion").gen ("Dembow").desc ("Golpe saturado y comprimido con cola corta.")
                .dirt (0.5f).comp (0.8f).rev (0.5f, 0.3f, 0.3f, 5).tail (1.8f));

        // ---- POP / HYPERPOP / EXPERIMENTAL ----
        add (P ("Glitch Explosion", "Stutter").gen ("Hyperpop, Pop, Experimental").desc ("La palabra se fragmenta digitalmente.")
                .stut (30, 20).dirt (0.25f, 0.6f).pitch (0, 12).echo (1, 0.35f, true).wide (2.0f).tail (2.5f));
        add (P ("Shimmer Rise", "Reverb").gen ("Pop, Hyperpop").desc ("Cola de reverb con octavas ascendentes.")
                .pitch (0, 12).harm (12, 0.5f).harm2v (24, 0.3f).rev (0.97f, 0.85f, 0.1f).filt (2, 400, 1500).tail (7.0f));
        add (P ("Vocal Morph", "Raro").gen ("Hyperpop, Experimental").desc ("De voz natural a textura sintetica.")
                .form (8).ring (220).filt (3, 6000, 900, 2.0f).dirt (0.2f, 0.35f).chor (0.4f).tail (4.0f));


        // ---- DETROIT FX (premium, limpio, sin exagerar) ----
        // MIDDLE: movimiento y caracter sobre la ultima palabra de las frases intermedias
        add (P ("Detroit Bounce", "Ecos").gen ("Detroit, Hip-Hop").mid().desc ("Delay estereo ritmico a 1/8 sobre la ultima palabra.")
                .echo (2, 0.38f, true).etone (6500, 0.1f).set ("lowCut", 160).tail (2.5f));
        add (P ("Stereo Throw", "Ecos").gen ("Detroit, Hip-Hop").mid().desc ("Manda la ultima palabra a un delay estereo amplio.")
                .echo (4, 0.42f, true).etone (7000, 0.12f).open (1.0f, 1.8f).rev (0.4f, 0.1f).tail (3.0f));
        add (P ("Slap Back", "Ecos").gen ("Detroit, Hip-Hop, Boom Bap").mid().desc ("Slapback corto y controlado.")
                .echoT (110, 0.15f).etone (5000, 0.0f).set ("lowCut", 180).tail (1.2f));
        add (P ("Pitch Accent", "Pitch").gen ("Detroit").mid().desc ("Movimiento sutil de tono en la ultima silaba.")
                .stut (180, 1).pitch (0, 2).rev (0.4f, 0.15f).tail (1.5f));
        add (P ("Rhythm Chop", "Stutter").gen ("Detroit").mid().desc ("Repeticiones limpias a 1/8 de la ultima palabra.")
                .stutS (2, 4).filt (2, 200, 200, 0.7f).tail (2.0f));
        // LAST: un cierre memorable
        add (P ("Detroit Signature", "Espacio").gen ("Detroit").desc ("Tono grueso, armonicos y cola estereo.")
                .harm (-12, 0.22f).dirt (0.18f).echo (3, 0.32f, true).etone (5000, 0.1f).rev (0.55f, 0.2f, 0.5f).wide (1.5f).tail (3.5f));
        add (P ("Wide Last Word", "Espacio").gen ("Detroit").desc ("La ultima palabra se abre amplia en estereo.")
                .open (1.0f, 2.0f).chor (0.3f).echo (2, 0.28f, true).rev (0.6f, 0.22f).tail (3.0f));
        add (P ("Deep 808 Tail", "Pitch").gen ("Detroit, Trap").desc ("Sub grave controlado que desciende como un 808.")
                .harm (-12, 0.55f).pitch (0, -5).set ("lowCut", 30).filt (1, 3000, 450, 0.7f).tail (2.5f));
        add (P ("Vocal Explosion", "Espacio").gen ("Detroit").desc ("Expansion amplia de delay y reverb.")
                .echo (3, 0.42f, true).etone (6000, 0.15f).rev (0.85f, 0.45f, 0.4f).open (1.0f, 1.9f).tail (5.0f));
        add (P ("Grand Finale", "Armonia").gen ("Detroit").desc ("Capas vocales, armonicos y una cola cinematica.")
                .harm (12, 0.28f).harm2v (-12, 0.32f).dirt (0.15f).echo (4, 0.32f, true).rev (0.9f, 0.5f, 0.35f, 30).wide (1.7f).tail (6.0f));
        add (P ("Smooth Tape Stop", "Pitch").gen ("Detroit, Hip-Hop").desc ("Tape stop musical y suave.")
                .tape().pitch (0, -12).dirt (0.12f).tail (1.6f));
        add (P ("Detroit Echo", "Ecos").gen ("Detroit").desc ("Delay estereo filtrado, profesional.")
                .echo (3, 0.48f, true).etone (3500, 0.15f).filt (3, 1500, 1500, 0.7f).tail (4.0f));

        // ---- AFROBEATS / AFROBEAT / DANCEHALL ----
        add (P ("Golden Hour Tail", "Espacio").gen ("Afrobeats").desc ("Eco calido a 1/8 con punto y reverb soleada.")
                .echo (3, 0.4f, true).etone (5000, 0.2f).rev (0.75f, 0.4f, 0.45f).chor (0.2f).tail (4.5f));
        add (P ("Afro Bounce Delay", "Ecos").gen ("Afrobeats, Afrobeat").desc ("Delay de tresillo que baila con el groove.")
                .echo (7, 0.45f, true).etone (6500).tail (3.5f));
        add (P ("Lagos Tape Echo", "Ecos").gen ("Afrobeat").desc ("Eco de cinta a 1/8 con punto, con wow y sala de resorte.")
                .echo (3, 0.55f, true).etone (2400, 0.8f).dirt (0.2f).rev (0.35f, 0.25f, 0.2f, 0).tail (4.0f));
        add (P ("Highlife Slap", "Ecos").gen ("Afrobeat, Afrobeats").desc ("Slapback corto y brillante.")
                .echoT (95, 0.2f).rev (0.35f, 0.15f).tail (1.6f));
        add (P ("Sound System Echo", "Ecos").gen ("Dancehall").desc ("Eco dub con feedback largo y filtrado.")
                .echo (5, 0.7f).etone (2200, 0.3f).filt (2, 300, 300).rev (0.7f, 0.25f).tail (7.0f));
        add (P ("Dub Siren Throw", "Raro").gen ("Dancehall, Experimental").desc ("Throw que sube como sirena dub.")
                .pitch (0, 5).echo (4, 0.6f, true).etone (3500, 0.3f).filt (3, 800, 2500, 1.4f).tail (5.0f));

        // =====================================================================
        // Libreria general (cierres universales, etiquetados por generos afines)
        // =====================================================================
        add (P ("Throw 1/4", "Ecos").gen ("Hip-Hop, Boom Bap, Trap, Reggaetón, Latin Trap").echo (4, 0.45f).rev (0.4f, 0.12f).filt (2, 250, 250).tail (3.0f));
        add (P ("Throw 1/8 Dotted", "Ecos").gen ("Hip-Hop, Boom Bap, Trap, Reggaetón, Latin Trap").echo (3, 0.5f, true).wide (1.5f).rev (0.5f, 0.15f).filt (2, 300, 300).tail (3.5f));
        add (P ("Ping Pong Oro", "Ecos").gen ("Hip-Hop, Boom Bap, Trap, Reggaetón, Latin Trap").echo (2, 0.55f, true).wide (1.4f).filt (1, 9000, 4000).tail (3.5f));
        add (P ("Eco Telefono", "Ecos").gen ("Hip-Hop, Boom Bap, Trap, Reggaetón, Latin Trap").echo (4, 0.5f).filt (3, 1400, 1400, 2.0f).dirt (0.35f).tail (3.0f));
        add (P ("Slapback 80s", "Ecos").gen ("Hip-Hop, Boom Bap, Trap, Reggaetón, Latin Trap").echoT (110, 0.25f).rev (0.3f, 0.1f).tail (1.5f));
        add (P ("Eco Infinito", "Ecos").gen ("Hip-Hop, Boom Bap, Trap, Reggaetón, Latin Trap").echo (4, 0.82f, true).filt (1, 12000, 1500).rev (0.7f, 0.25f).tail (8.0f));
        add (P ("Triplet Bounce", "Ecos").gen ("Hip-Hop, Boom Bap, Trap, Reggaetón, Latin Trap").echo (7, 0.5f, true).wide (1.3f).tail (3.0f));
        add (P ("Media Nota Oscura", "Ecos").gen ("Hip-Hop, Boom Bap, Trap, Reggaetón, Latin Trap").echo (6, 0.6f).filt (1, 3000, 700).rev (0.6f, 0.2f).tail (5.0f));
        add (P ("Catedral", "Reverb").gen ("R&B, Alternative R&B, Soul, Pop, Melodic Trap").rev (0.95f, 0.75f, 0.3f).wide (1.5f).tail (7.0f));
        add (P ("Plate Brillante", "Reverb").gen ("R&B, Alternative R&B, Soul, Pop, Melodic Trap").rev (0.7f, 0.6f, 0.1f).filt (2, 400, 400).tail (4.0f));
        add (P ("Sala Pequena", "Reverb").gen ("R&B, Alternative R&B, Soul, Pop, Melodic Trap").rev (0.45f, 0.45f, 0.5f).tail (2.5f));
        add (P ("Freeze Angel", "Reverb").gen ("R&B, Alternative R&B, Soul, Pop, Melodic Trap").rev (0.95f, 0.85f, 0.2f).frz().wide (1.6f).tail (8.0f).trim (-3));
        add (P ("Nube Oscura", "Reverb").gen ("R&B, Alternative R&B, Soul, Pop, Melodic Trap").rev (0.92f, 0.8f, 0.8f).filt (1, 2500, 600).tail (6.0f));
        add (P ("Halo Agudo", "Reverb").gen ("R&B, Alternative R&B, Soul, Pop, Melodic Trap").rev (0.85f, 0.7f, 0.0f).filt (2, 1500, 3000).pitch (12, 12).trim (-4).tail (5.0f));
        add (P ("Reverb + Eco", "Reverb").gen ("R&B, Alternative R&B, Soul, Pop, Melodic Trap").rev (0.8f, 0.55f).echo (4, 0.35f).tail (5.0f));
        add (P ("Lavado Total", "Reverb").gen ("R&B, Alternative R&B, Soul, Pop, Melodic Trap").rev (1.0f, 1.0f, 0.4f).wide (2.0f).tail (9.0f).trim (-3));
        add (P ("Reverse Simple", "Reverse").gen ("Trap, Melodic Trap, Hyperpop, Experimental").rvs().rev (0.6f, 0.25f).tail (2.5f));
        add (P ("Reverse Reverb", "Reverse").gen ("Trap, Melodic Trap, Hyperpop, Experimental").rvs().rev (0.9f, 0.7f).wide (1.4f).tail (4.5f));
        add (P ("Reverse Eco", "Reverse").gen ("Trap, Melodic Trap, Hyperpop, Experimental").rvs().echo (3, 0.5f, true).tail (4.0f));
        add (P ("Reverse Grave", "Reverse").gen ("Trap, Melodic Trap, Hyperpop, Experimental").rvs().pitch (-12, -12).rev (0.7f, 0.4f).tail (4.0f));
        add (P ("Reverse Agudo", "Reverse").gen ("Trap, Melodic Trap, Hyperpop, Experimental").rvs().pitch (12, 12).filt (2, 600, 600).rev (0.7f, 0.4f).tail (3.5f).trim (-3));
        add (P ("Fantasma", "Reverse").gen ("Trap, Melodic Trap, Hyperpop, Experimental").rvs().filt (3, 2000, 900, 1.5f).rev (0.95f, 0.8f, 0.6f).wide (1.8f).tail (6.0f));
        add (P ("Rebobinar", "Reverse").gen ("Trap, Melodic Trap, Hyperpop, Experimental").rvs().pitch (0, 7).echo (2, 0.3f).tail (3.0f));
        add (P ("Reverse Freeze", "Reverse").gen ("Trap, Melodic Trap, Hyperpop, Experimental").rvs().rev (0.95f, 0.85f).frz().tail (7.0f).trim (-3));
        add (P ("Stutter 1/16", "Stutter").gen ("Drill, UK Drill, NY Drill, Dembow, Hyperpop").stut (110, 6).rev (0.4f, 0.15f).tail (2.0f));
        add (P ("Stutter Rapido", "Stutter").gen ("Drill, UK Drill, NY Drill, Dembow, Hyperpop").stut (55, 10).tail (1.5f));
        add (P ("Tartamudo", "Stutter").gen ("Drill, UK Drill, NY Drill, Dembow, Hyperpop").stut (160, 4).echo (2, 0.25f).tail (2.5f));
        add (P ("Glitch Bajando", "Stutter").gen ("Drill, UK Drill, NY Drill, Dembow, Hyperpop").stut (90, 8).pitch (0, -12).tail (2.0f));
        add (P ("Glitch Subiendo", "Stutter").gen ("Drill, UK Drill, NY Drill, Dembow, Hyperpop").stut (90, 8).pitch (0, 12).filt (2, 200, 1500).tail (2.0f));
        add (P ("Machine Gun", "Stutter").echo (1, 0.3f, true).open (0.4f, 1.8f).gen ("Drill, UK Drill, NY Drill, Dembow, Hyperpop").stut (35, 16).dirt (0.4f).tail (1.5f));
        add (P ("Stutter Espacial", "Stutter").gen ("Drill, UK Drill, NY Drill, Dembow, Hyperpop").stut (120, 5).rev (0.9f, 0.6f).wide (1.7f).tail (4.0f));
        add (P ("Roll Filtrado", "Stutter").gen ("Drill, UK Drill, NY Drill, Dembow, Hyperpop").stut (70, 12).filt (1, 8000, 400, 2.5f).tail (2.0f));
        add (P ("Tape Stop", "Pitch y Tape").gen ("Trap, Hip-Hop, Dembow, Latin Trap").tape().pitch (0, -24).tail (1.2f));
        add (P ("Tape Stop Lento", "Pitch y Tape").gen ("Trap, Hip-Hop, Dembow, Latin Trap").tape().pitch (0, -24).rev (0.5f, 0.2f).tail (2.5f));
        add (P ("Octava Abajo", "Pitch y Tape").gen ("Trap, Hip-Hop, Dembow, Latin Trap").pitch (-12, -12).rev (0.6f, 0.3f).echo (4, 0.3f).tail (3.5f));
        add (P ("Octava Arriba", "Pitch y Tape").gen ("Trap, Hip-Hop, Dembow, Latin Trap").pitch (12, 12).rev (0.6f, 0.3f).echo (4, 0.3f).tail (3.5f).trim (-3));
        add (P ("Chipmunk Eco", "Pitch y Tape").gen ("Trap, Hip-Hop, Dembow, Latin Trap").pitch (12, 19).echo (2, 0.45f, true).tail (3.0f).trim (-3));
        add (P ("Demonio", "Pitch y Tape").gen ("Trap, Hip-Hop, Dembow, Latin Trap").tape().pitch (-7, -19).dirt (0.5f).rev (0.8f, 0.4f, 0.7f).tail (3.5f));
        add (P ("Sirena", "Pitch y Tape").gen ("Trap, Hip-Hop, Dembow, Latin Trap").tape().pitch (-5, 12).echo (4, 0.4f).tail (3.0f));
        add (P ("Quinta Celestial", "Pitch y Tape").gen ("Trap, Hip-Hop, Dembow, Latin Trap").pitch (7, 7).rev (0.9f, 0.7f).wide (1.6f).tail (5.0f).trim (-2));
        add (P ("Radio Vieja", "Lo-Fi").gen ("Boom Bap, Hip-Hop, Alternative R&B, Experimental").filt (3, 1200, 1200, 1.8f).dirt (0.5f, 0.3f).echo (4, 0.3f).tail (3.0f));
        add (P ("Cassette", "Lo-Fi").gen ("Boom Bap, Hip-Hop, Alternative R&B, Experimental").tape().filt (1, 5000, 5000).dirt (0.3f, 0.15f).pitch (0, -1).rev (0.4f, 0.2f).tail (3.0f));
        add (P ("8-Bit", "Lo-Fi").pitch (12, 12).stut (90, 3).gen ("Boom Bap, Hip-Hop, Alternative R&B, Experimental").dirt (0.2f, 0.8f).echo (2, 0.35f).tail (2.0f));
        add (P ("Walkie Talkie", "Lo-Fi").gen ("Boom Bap, Hip-Hop, Alternative R&B, Experimental").filt (3, 1800, 1800, 3.0f).dirt (0.7f, 0.4f).tail (1.5f));
        add (P ("Vinilo Lejano", "Lo-Fi").gen ("Boom Bap, Hip-Hop, Alternative R&B, Experimental").filt (1, 3500, 1500).dirt (0.2f, 0.2f).rev (0.7f, 0.5f, 0.7f).tail (4.0f));
        add (P ("Crusher Eco", "Lo-Fi").gen ("Boom Bap, Hip-Hop, Alternative R&B, Experimental").dirt (0.3f, 0.6f).echo (3, 0.55f, true).tail (3.5f));
        add (P ("Distorsion Cola", "Lo-Fi").gen ("Boom Bap, Hip-Hop, Alternative R&B, Experimental").dirt (0.9f).comp (0.7f).filt (1, 6000, 2000).echo (2, 0.45f).tail (3.0f).trim (-4));
        add (P ("Bajo el Agua", "Lo-Fi").gen ("Boom Bap, Hip-Hop, Alternative R&B, Experimental").filt (1, 900, 300, 2.0f).rev (0.8f, 0.6f, 0.9f).tail (4.0f));
        add (P ("Galaxia", "Espacio").harm (12, 0.3f).set ("revPre", 120).gen ("Melodic Trap, Afrobeats, Pop, R&B, Dancehall").echo (3, 0.6f, true).rev (0.95f, 0.7f).wide (2.0f).tail (8.0f));
        add (P ("Flotando", "Espacio").gen ("Melodic Trap, Afrobeats, Pop, R&B, Dancehall").pitch (0, 12).rev (0.95f, 0.8f).wide (1.8f).tail (7.0f).trim (-3));
        add (P ("Estadio", "Espacio").gen ("Melodic Trap, Afrobeats, Pop, R&B, Dancehall").echo (4, 0.45f).rev (0.85f, 0.5f).wide (1.6f).tail (5.0f));
        add (P ("Ola", "Espacio").gen ("Melodic Trap, Afrobeats, Pop, R&B, Dancehall").filt (1, 600, 12000, 1.2f).rev (0.9f, 0.6f).echo (3, 0.4f, true).tail (6.0f));
        add (P ("Despegue", "Espacio").gen ("Melodic Trap, Afrobeats, Pop, R&B, Dancehall").filt (2, 100, 4000, 1.5f).pitch (0, 12).echo (2, 0.5f, true).tail (4.0f).trim (-2));
        add (P ("Aterrizaje", "Espacio").gen ("Melodic Trap, Afrobeats, Pop, R&B, Dancehall").filt (1, 15000, 300, 1.5f).pitch (0, -12).rev (0.8f, 0.5f).tail (4.0f));
        add (P ("Coro Infinito", "Espacio").gen ("Melodic Trap, Afrobeats, Pop, R&B, Dancehall").rev (0.98f, 0.9f, 0.3f).frz().pitch (0, 0).wide (2.0f).tail (10.0f).trim (-4));
        add (P ("Eco Montana", "Espacio").gen ("Melodic Trap, Afrobeats, Pop, R&B, Dancehall").echoT (650, 0.6f, true).rev (0.9f, 0.4f, 0.6f).filt (1, 8000, 2500).tail (7.0f));
        add (P ("Robot", "Raro").gen ("Experimental, Hyperpop").stut (12, 40).dirt (0.4f, 0.3f).tail (1.5f));
        add (P ("Alien", "Raro").gen ("Experimental, Hyperpop").pitch (12, -12).filt (3, 600, 4000, 4.0f).echo (2, 0.5f, true).tail (3.0f));
        add (P ("Sueno Febril", "Raro").gen ("Experimental, Hyperpop").rvs().pitch (-5, 5).rev (0.95f, 0.7f).echo (5, 0.5f, true).tail (6.0f));
        add (P ("Wah Final", "Raro").gen ("Experimental, Hyperpop").filt (3, 400, 3500, 5.0f).echo (4, 0.4f).tail (3.0f));
        add (P ("Caida Libre", "Raro").gen ("Experimental, Hyperpop").stut (100, 6).pitch (0, -24).rev (0.8f, 0.5f).tail (2.5f));
        add (P ("Espejo", "Raro").gen ("Experimental, Hyperpop").rvs().stut (140, 3).echo (2, 0.4f, true).wide (2.0f).tail (3.0f));
        add (P ("Fantasma Robot", "Raro").gen ("Experimental, Hyperpop").stut (20, 30).rev (0.95f, 0.8f).pitch (-12, -12).tail (5.0f));
        add (P ("Tormenta", "Raro").gen ("Experimental, Hyperpop").dirt (0.8f, 0.5f).rev (1.0f, 0.8f, 0.2f).echo (1, 0.6f, true).wide (2.0f).tail (6.0f).trim (-6));

        // ---- INSANE: los de la biblioteca de la maqueta (al final: los numeros de programa de antes no cambian) ----
        add (P ("Dark Trap Vibes", "Vocal FX").gen ("Trap").desc ("Deep and dark vibes for trap vocals.").pitch (0, -5).rev (0.92f, 0.62f, 0.72f, 40).echo (5, 0.42f, true).etone (1900).filt (1, 9000, 1300).wide (1.6f).tail (6.0f));
        add (P ("RNB Nights", "Vocal FX").gen ("R&B, Alternative R&B").desc ("Silky late night space with a soft chorus.").rev (0.78f, 0.55f, 0.35f, 30).echo (5, 0.3f).etone (4200).chor (0.45f).harm (7, 0.22f).wide (1.5f).tail (5.0f));
        add (P ("Reggaeton Heat", "Vocal FX").gen ("Reggaetón, Dembow").desc ("Dembow bounce that swings side to side.").echo (3, 0.52f, true).etone (5200).rev (0.4f, 0.22f).dirt (0.25f).wide (1.7f).tail (3.2f));
        add (P ("Urban Flow", "Vocal FX").gen ("Hip-Hop, Latin Trap").desc ("Tight slap and grit that keeps the flow moving.").echo (2, 0.34f).etone (3000).dirt (0.42f).rev (0.3f, 0.18f).tail (2.2f));
        add (P ("Pop Dream", "Vocal FX").gen ("Pop").desc ("Bright dreamy lift with an octave of air.").harm (12, 0.3f).rev (0.88f, 0.6f, 0.15f, 25).echo (4, 0.35f, true).etone (9000).open (1.0f, 1.9f).tail (6.0f).trim (-2));
        add (P ("House Pulse", "Vocal FX").gen ("House, Dance").desc ("Four on the floor echo with a filter that opens.").echo (4, 0.62f, true).etone (7000).filt (1, 700, 11000, 1.6f).rev (0.45f, 0.25f).tail (5.0f));
        add (P ("Dancefloor Energy", "Vocal FX").gen ("Dance, House").desc ("Vocal chop that climbs into the drop.").stutS (2, 8).pitch (0, 7).filt (2, 150, 1800).rev (0.6f, 0.35f).wide (1.6f).tail (2.6f));
        add (P ("Melodic Trap", "Vocal FX").gen ("Melodic Trap, Trap").desc ("Floating fifths over a long plate.").harm (7, 0.35f).rev (0.9f, 0.58f, 0.3f, 35).echo (3, 0.38f, true).etone (5600).wide (1.7f).tail (5.5f));
        add (P ("Deep House Dub", "Vocal FX").gen ("House").desc ("Dark dub delay drowning in a warm hall.").echo (5, 0.66f, true).etone (1500).rev (0.85f, 0.5f, 0.75f).filt (1, 4200, 700).tail (7.0f));
        add (P ("Piano House Lift", "Vocal FX").gen ("House").desc ("Classic shiny plate with a quick 1/8 answer.").rev (0.62f, 0.5f, 0.1f, 12).echo (2, 0.3f).etone (11000).harm (12, 0.18f).tail (3.4f));
        add (P ("Festival Drop", "Vocal FX").gen ("Dance, Pop").desc ("Reversed build that explodes wide.").rvs().rev (0.95f, 0.7f, 0.2f).filt (2, 90, 2600, 1.3f).open (0.6f, 2.0f).tail (4.5f).trim (-2));
        add (P ("Chopped Dancer", "Vocal FX").gen ("Dance, House").desc ("Fast 1/16 chops with a robotic shine.").stutS (1, 16).dirt (0.3f, 0.12f).echo (2, 0.4f, true).tail (2.4f));
        add (P ("Neon Circuit", "Vocal FX").gen ("Electronic").desc ("Metallic ring and crushed echoes that bounce in 1/16.").ring (220).dirt (0.25f, 0.28f).echo (1, 0.5f, true).etone (6500).rev (0.4f, 0.2f).tail (3.0f));
        add (P ("Supersaw Choir", "Vocal FX").gen ("Electronic, Dance").desc ("Stacked octaves and fifths that open like a synth.").harm (12, 0.4f).harm2v (7, 0.32f).chor (0.6f).rev (0.85f, 0.5f, 0.15f).filt (1, 1200, 14000).open (0.8f, 2.0f).tail (5.0f).trim (-2));
        add (P ("Acid Sweep", "Vocal FX").gen ("Electronic, House").desc ("Resonant filter that squelches down over dotted echoes.").filt (1, 7000, 260, 4.5f).echo (3, 0.5f).dirt (0.3f).rev (0.35f, 0.18f).tail (3.4f));
        add (P ("Zero Gravity", "Vocal FX").gen ("Electronic, Experimental").desc ("The word freezes and floats an octave up.").frz().pitch (0, 12).rev (1.0f, 0.8f, 0.1f).wide (2.0f).tail (7.0f).trim (-3));

        return v;
    }
}

const std::vector<TailPreset>& getFactoryPresets()
{
    static const std::vector<TailPreset> presets = build();
    return presets;
}

const juce::StringArray& allGenres()
{
    static const juce::StringArray g = [] {
        juce::StringArray a;
        for (auto* s : { "Trap", "Melodic Trap", "Drill", "UK Drill", "NY Drill", "Hip-Hop", "Boom Bap", "R&B", "Alternative R&B", "Soul",
                         "Reggaetón", "Latin Trap", "Dembow", "Pop", "Hyperpop", "Afrobeats", "Dancehall", "Afrobeat", "Experimental", "Detroit", "House", "Dance", "Electronic" })
            a.add (juce::String::fromUTF8 (s));
        return a;
    }();
    return g;
}

const juce::StringArray& allEffectTypes()
{
    static const juce::StringArray t { "Delay", "Reverb", "Reverse", "Stutter", "Pitch", juce::String::fromUTF8 ("Armonía"),
                                       juce::String::fromUTF8 ("Distorsión"), "Lo-Fi", juce::String::fromUTF8 ("Estéreo"), "Especial" };
    return t;
}

juce::String positionName (PhrasePos p)
{
    return p == PhrasePos::First ? "First" : p == PhrasePos::Middle ? "Middle" : "Last";
}

juce::Colour getGenreColour (const juce::String& g)
{
    if (g.containsIgnoreCase ("Drill"))                         return juce::Colour (0xffff5a5a);
    if (g == "Trap" || g == "Melodic Trap")                     return juce::Colour (0xffb06bff);
    if (g == "Hip-Hop" || g == "Boom Bap")                      return juce::Colour (0xffffc94d);
    if (g.contains ("R&B") || g == "Soul")                      return juce::Colour (0xffff8fb8);
    if (g.startsWith ("Reggae") || g == "Latin Trap" || g == "Dembow") return juce::Colour (0xff3dffd0);
    if (g == "Pop" || g == "Hyperpop")                          return juce::Colour (0xffff7af2);
    if (g.startsWith ("Afro") || g == "Dancehall")              return juce::Colour (0xffffa23d);
    if (g == "House" || g == "Dance" || g == "Electronic")                           return juce::Colour (0xffb6ff5c);
    if (g == "Detroit")                                         return juce::Colour (0xff4da3ff);
    if (g == "Experimental")                                    return juce::Colour (0xff7ad7ff);
    if (g == "Favoritos")                                       return juce::Colour (0xffffd75e);
    return juce::Colour (0xff9d97b8);
}
