#include "features/registry.hpp"

#include "core/log.hpp"
#include "features/feature.hpp"

namespace sinewave::features {

void register_builtin_features() {
    // Feature modules are registered here, for example:
    //   class Bunnyhop : public Feature {
    //   public:
    //       Bunnyhop() : Feature("Bunnyhop", "Misc", "Auto-jump while holding space") {}
    //       void on_enable() override { ... }
    //       void on_frame() override { ... }
    //   };
    //   FeatureManager::instance().add<Bunnyhop>();
    log::info("built-in feature registration: {} features", FeatureManager::instance().features().size());
}

} // namespace sinewave::features
