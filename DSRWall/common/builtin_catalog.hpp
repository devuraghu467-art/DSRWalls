#pragma once

namespace dsr {

struct BuiltinSceneInfo {
    int sceneIndex;
    const char* id;
    const char* title;
    const char* category;
};

inline constexpr BuiltinSceneInfo kBuiltinScenes[36] = {
    // Base (3)
    {  0, "obsidian-waves",           "Obsidian Waves",           "Base" },
    {  1, "alpine-night",             "Alpine Twilight",          "Base" },
    {  2, "orchid-glass",             "Orchid Glass Prisms",      "Base" },
    // Nature (6)
    {  3, "sakura-wind-temple",       "Sakura Wind Temple",       "Nature" },
    {  4, "aurora-borealis-fjord",    "Aurora Borealis Fjord",    "Nature" },
    {  5, "enchanted-firefly-woods",  "Enchanted Firefly Woods",  "Nature" },
    {  6, "golden-koi-lotus",         "Golden Koi Lotus Pond",    "Nature" },
    {  7, "monsoon-lightning-peaks",  "Monsoon Lightning Peaks",  "Nature" },
    {  8, "bioluminescent-tide",      "Bioluminescent Tide",      "Nature" },
    // Anime (6)
    {  9, "shinkansen-neon-dusk",     "Shinkansen Neon Dusk",     "Anime" },
    { 10, "sky-lantern-festival",     "Sky Lantern Festival",     "Anime" },
    { 11, "comet-over-fuji",          "Comet Over Mt. Fuji",      "Anime" },
    { 12, "rooftop-rain-nostalgia",   "Rooftop Rain Nostalgia",   "Anime" },
    { 13, "spirited-bathhouse-mist",  "Spirited Bathhouse Mist",  "Anime" },
    { 14, "starlight-shrine-steps",   "Starlight Shrine Steps",   "Anime" },
    // Samurai (5)
    { 15, "ronin-blood-moon",         "Ronin Blood Moon",         "Samurai" },
    { 16, "katana-forge-embers",      "Katana Forge Embers",      "Samurai" },
    { 17, "bamboo-duel-mist",         "Bamboo Duel Mist",         "Samurai" },
    { 18, "ashina-snowfall-shrine",   "Ashina Snowfall Shrine",   "Samurai" },
    { 19, "crimson-eclipse-bushido",  "Crimson Eclipse Bushido",  "Samurai" },
    // Aesthetic (6)
    { 20, "liquid-velvet-horizon",    "Liquid Velvet Horizon",    "Aesthetic" },
    { 21, "synthwave-outrun-1984",    "Synthwave Outrun 1984",    "Aesthetic" },
    { 22, "lofi-midnight-window",     "Lofi Midnight Window",     "Aesthetic" },
    { 23, "prismatic-glass-caustics", "Prismatic Glass Caustics", "Aesthetic" },
    { 24, "floating-torii-mirage",    "Floating Torii Mirage",    "Aesthetic" },
    { 25, "golden-hour-dunes",        "Golden Hour Sand Dunes",   "Aesthetic" },
    // Cyberpunk (5)
    { 26, "neo-tokyo-rain-alley",     "Neo-Tokyo Rain Alley",     "Cyberpunk" },
    { 27, "orbital-ring-station",     "Orbital Ring Station",     "Cyberpunk" },
    { 28, "quantum-matrix-stream",    "Quantum Matrix Stream",    "Cyberpunk" },
    { 29, "cybernetic-grid-pulse",    "Cybernetic Grid Pulse",    "Cyberpunk" },
    { 30, "mecha-hangar-sparks",      "Mecha Hangar Sparks",      "Cyberpunk" },
    // Cosmic (5)
    { 31, "gargantua-black-hole",     "Gargantua Black Hole",     "Cosmic" },
    { 32, "pillars-of-nebula",        "Pillars of Nebula",        "Cosmic" },
    { 33, "saturn-rings-drift",       "Saturn Rings Drift",       "Cosmic" },
    { 34, "supernova-shockwave",      "Supernova Shockwave",      "Cosmic" },
    { 35, "binary-suns-horizon",      "Binary Suns Horizon",      "Cosmic" },
};

} // namespace dsr
