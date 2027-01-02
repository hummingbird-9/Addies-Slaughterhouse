#pragma once

namespace hb {

// Injects the shared "rotting pale wood" CSS for the HUD, dialogue and menu layers.
// Every game on the engine can restyle by overriding the :root variables.
namespace Theme {
void Apply();
}

} // namespace hb
