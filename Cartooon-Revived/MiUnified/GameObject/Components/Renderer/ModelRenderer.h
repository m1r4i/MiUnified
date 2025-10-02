#pragma once
#include "../../DataSet/Model/ModelData.h"
#include "Renderer.h"

namespace GameObjectSystem {
        namespace Renderer {

            class ModelRenderer : public Renderer {
            public:
                ModelRenderer(const std::shared_ptr<DataSet::ModelData>& model)
                    : m_model(model) {
                }

                void Submit(RenderQueue& queue, RenderContext& ctx) override;

                void SetModel(const std::shared_ptr<DataSet::ModelData>& model) {
                    m_model = model;
                }

                const std::shared_ptr<DataSet::ModelData>& GetModel() const {
                    return m_model;
                }

            private:
                std::shared_ptr<DataSet::ModelData> m_model;
            };

        } // namespace Renderer
} // namespace GameObjectSystem
