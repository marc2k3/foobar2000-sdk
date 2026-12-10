#pragma once

#include "wait_queue.h"
#include <functional>
#include <mutex>
#include <memory>

namespace pfc {

	class cmdThread {
	public:
		typedef std::function<void()> cmd_t;
		typedef pfc::waitQueue<cmd_t> queue_t;

		void add(cmd_t c) {
			std::call_once(m_once, [q = m_queue] {
				pfc::splitThread([q] {
					cmd_t cmd;
					while (q->get(cmd)) {
						cmd();
					}
				});
			});
			m_queue->put(c);
		}

		void shutdown() noexcept {
            m_queue->set_eof();
		}
		~cmdThread() noexcept {
			shutdown();
		}
	private:
		const std::shared_ptr< queue_t > m_queue = std::make_shared<queue_t>();
        std::once_flag m_once;
	};

}
