#ifndef DICE_FX_H
#define DICE_FX_H

#include <chrono>
#include <cstdint>
#include <mutex>
#include <vector>

namespace irr { namespace video { class IVideoDriver; } }

namespace ygo {

// Thread-safe bridge from duel message parsing to the render-thread effect.
class DiceFX {
public:
	struct Roll {
		uint8_t player = 0;
		std::vector<uint8_t> results;
		uint64_t sequence = 0;
	};

	void Record(uint8_t player, const std::vector<uint8_t>& results);
	void Draw(irr::video::IVideoDriver* driver, int width, int height);

private:
	std::mutex mutex_;
	Roll latest_;
	std::chrono::steady_clock::time_point started_{};
	bool active_ = false;
};

}

#endif // DICE_FX_H
