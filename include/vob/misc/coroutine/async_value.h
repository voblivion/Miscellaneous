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
		class awaiter
		{
		public:
			explicit awaiter(async_value& a_asyncValue) noexcept
				: m_asyncValue{ a_asyncValue }
			{
			}

			bool await_ready() const noexcept
			{
				return m_asyncValue.has_value();
			}

			template <typename TPromise>
			void await_suspend(std::coroutine_handle<TPromise> a_handle)
			{
				m_asyncValue.m_waiters.push_back(waiter{ a_handle, a_handle.promise().queue });
			}

			TValue const& await_resume() const
			{
				return m_asyncValue.value();
			}

		private:
			async_value& m_asyncValue;
		};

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

		awaiter operator co_await() noexcept
		{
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
