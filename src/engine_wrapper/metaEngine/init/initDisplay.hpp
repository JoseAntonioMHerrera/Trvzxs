#pragma once

#include "initContext.hpp"

#include <SDL2/SDL.h>

// Forward-decl rather than including scene.hpp — keeps the wrapper layer's
// C++ Scene class out of the include graph for all downstream TUs that pull
// in metaEngine.hpp.
class Scene;

void metaInitDisplay(MetaInitContext &ctx, Scene *scene, SDL_Window *window);
