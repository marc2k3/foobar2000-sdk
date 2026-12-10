#pragma once
#include <memory>
namespace pfc {
	class stop_token_lite {
	public:
		using data = std::shared_ptr<const volatile bool>;
		stop_token_lite(data const& arg) : m_data(arg) {}
		bool stop_requested() const noexcept { return *m_data; }
		operator bool() const noexcept { return stop_requested(); }
	private:
		const data m_data;
	};
	class stop_source_lite {
	public:
		void request_stop() noexcept { *m_data = true; }
		bool stop_requested() const noexcept { return *m_data; }
		stop_token_lite get_token() const { return stop_token_lite(m_data); }
	private:
		std::shared_ptr<volatile bool> m_data = std::make_shared<volatile bool>(false);
	};
}