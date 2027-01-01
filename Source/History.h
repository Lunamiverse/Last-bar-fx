#pragma once
#include <memory>
#include "Timeline.h"

//==============================================================================
// HISTORIAL: cada paso es una foto de las zonas. El audio no se repite en cada foto (se comparte mientras no cambie).
// Los nombres de los pasos salen de comparar dos fotos, asi que siempre dicen lo que de verdad cambio.
//==============================================================================
namespace history
{
    struct RegionSnap { TimelineRegion r; std::shared_ptr<const juce::AudioBuffer<float>> audio; };     // r.source queda vacio
    struct Snap { std::vector<RegionSnap> regions; juce::int64 timeMs = 0; };

    Snap take (const std::vector<TimelineRegion>&, const Snap* previous);          // previous: para compartir el audio
    bool same (const Snap&, const std::vector<TimelineRegion>&);
    bool same (const TimelineRegion&, const TimelineRegion&);                       // sin mirar el audio
    bool sameLayer (const FxLayer&, const FxLayer&);
    std::vector<TimelineRegion> view (const Snap&);                                 // zonas sin audio, para comparar
    juce::String describe (const std::vector<TimelineRegion>& before, const std::vector<TimelineRegion>& after);

    // Quita UN cambio viejo (before -> after) de las zonas actuales y deja los cambios de despues.
    // Solo toca lo que sigue como lo dejo ese cambio. false = ya no queda nada de el.
    bool revert (const Snap& before, const Snap& after, std::vector<TimelineRegion>& current, std::vector<int>& needAudio);
}
