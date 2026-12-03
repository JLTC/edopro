#ifndef DICE_FX_H
#define DICE_FX_H

#include <cstdint>
#include <mutex>
#include <vector>

namespace ygo {

// Thread-safe handoff point between duel message parsing and future FX rendering.
class DiceFX {
public:
	struct Roll {
		uint8_t player = 0;
		std::vector<uint8_t> results;
		uint64_t sequence = 0;
	};

	void Record(uint8_t player, const std::vector<uint8_t>& results) {
		std::lock_guard<std::mutex> lock(mutex_);
		latest_.player = player;
		latest_.results = results;
		latest_.sequence++;
	}

	Roll Latest() const {
		std::lock_guard<std::mutex> lock(mutex_);
		return latest_;
	}

private:
	mutable std::mutex mutex_;
	Roll latest_;
};

}

#endif // DICE_FX_H
