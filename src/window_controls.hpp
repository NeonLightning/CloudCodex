#pragma once
#include <string_view>

// The same control silhouettes are used by the GTK and Win32 title bars.
enum class Trim { Square, Round, Bevel, Cut, Outline };
inline Trim controlTrim(std::string_view name) {
  if (name == "Acid Burn" || name == "Cereal Killer" ||
      name == "Phantom Phreak" || name == "Da Vinci Virus")
    return Trim::Round;
  if (name == "Joey" || name == "Lord Nikon")
    return Trim::Bevel;
  if (name == "Blade" || name == "Night City" || name == "Cyberpunk 2077")
    return Trim::Cut;
  if (name == "Terminal 80" || name == "Gibson" || name == "Gibson Grid" ||
      name == "The Plague" || name == "Razor")
    return Trim::Outline;
  return Trim::Square;
}
