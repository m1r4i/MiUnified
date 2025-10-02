#pragma once
#include "../Component.h"

namespace GameObjectSystem {
	class RenderQueue;
	struct RenderContext;
		namespace Renderer {
			class Renderer : public Component {
			public:
				virtual void Submit(RenderQueue& queue, RenderContext& ctx) = 0;
			};
		}
}