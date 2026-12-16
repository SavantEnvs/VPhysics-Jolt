// Globals the engine's tier2 library defines for a vphysics module. Only the Jolt debug renderer
// (vjolt_debugrender.cpp) reads g_pMaterialSystem, and nothing here enables debug rendering, so it
// stays null. (tier2 itself would pull in the material system and filesystem.)
class IMaterialSystem;
IMaterialSystem *g_pMaterialSystem = nullptr;
