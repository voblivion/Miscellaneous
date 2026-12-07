#pragma once

#include "vob/misc/coroutine/resume_queue.h"

#include <coroutine>
#include <optional>
#include <utility>
#include <vector>


namespace vob::misco
{
	template <typename TValue>
	class async_value
	{
	public:
		async_value() = default;
		async_value(async_value const&) = delete;
		async_value& operator=(async_value const&) = delete;

		void set(TValue a_value)
		{
			m_value = std::move(a_value);
			for (auto const& waiter : m_waiters)
			{
				waiter.queue->push(waiter.handle);
			}
			m_waiters.clear();
		}

		bool has_value() const noexcept
		{
			return m_value.has_value();
		}

		TValue const& value() const
		{
			return *m_value;
		}

		auto operator co_await() noexcept
		{
			struct awaiter
			{
				async_value& self;

				bool await_ready() const noexcept
				{
					return self.has_value();
				}

				template <typename TPromise>
				void await_suspend(std::coroutine_handle<TPromise> a_handle)
				{
					self.m_waiters.push_back(waiter{ a_handle, a_handle.promise().queue });
				}

				TValue const& await_resume() const
				{
					return self.value();
				}
			};
			return awaiter{ *this };
		}

	private:
		struct waiter
		{
			std::coroutine_handle<> handle;
			resume_queue* queue = nullptr;
		};

		std::optional<TValue> m_value;
		std::vector<waiter> m_waiters;
	};
}
