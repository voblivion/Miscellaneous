#pragma once

#include "vob/misc/coroutine/resume_queue.h"

#include <coroutine>
#include <exception>
#include <optional>
#include <type_traits>
#include <utility>


namespace vob::misco
{
	namespace detail
	{
		struct task_final_awaiter
		{
			bool await_ready() const noexcept
			{
				return false;
			}

			template <typename TPromise>
			void await_suspend(std::coroutine_handle<TPromise> a_handle) const
			{
				auto const& promise = a_handle.promise();
				if (promise.continuation)
				{
					promise.queue->push(promise.continuation);
				}
			}

			void await_resume() const noexcept {}
		};

		struct task_promise_base
		{
			std::coroutine_handle<> continuation;
			resume_queue* queue = nullptr;

			std::suspend_always initial_suspend() const noexcept
			{
				return {};
			}

			task_final_awaiter final_suspend() const noexcept
			{
				return {};
			}

			void unhandled_exception() const noexcept
			{
				std::terminate();
			}
		};

		template <typename TValue>
		struct task_promise : task_promise_base
		{
			std::optional<TValue> value;

			void return_value(TValue a_value)
			{
				value = std::move(a_value);
			}
		};

		template <>
		struct task_promise<void> : task_promise_base
		{
			void return_void() const noexcept {}
		};
	}

	template <typename TValue = void>
	class [[nodiscard]] task
	{
	public:
		struct promise_type : detail::task_promise<TValue>
		{
			task get_return_object() noexcept
			{
				return task{ std::coroutine_handle<promise_type>::from_promise(*this) };
			}
		};

		class awaiter
		{
		public:
			explicit awaiter(std::coroutine_handle<promise_type> a_child) noexcept
				: m_child{ a_child }
			{
			}

			bool await_ready() const noexcept
			{
				return false;
			}

			template <typename TPromise>
			std::coroutine_handle<> await_suspend(std::coroutine_handle<TPromise> a_parent) noexcept
			{
				auto& childPromise = m_child.promise();
				childPromise.continuation = a_parent;
				childPromise.queue = a_parent.promise().queue;
				return m_child;
			}

			TValue await_resume()
			{
				if constexpr (!std::is_void_v<TValue>)
				{
					return std::move(*m_child.promise().value);
				}
			}

		private:
			std::coroutine_handle<promise_type> m_child;
		};

		task(task&& a_other) noexcept
			: m_handle{ std::exchange(a_other.m_handle, {}) }
		{
		}

		task& operator=(task&& a_other) noexcept
		{
			if (this != &a_other)
			{
				reset();
				m_handle = std::exchange(a_other.m_handle, {});
			}
			return *this;
		}

		task(task const&) = delete;
		task& operator=(task const&) = delete;

		~task()
		{
			reset();
		}

		void start(resume_queue& a_queue)
		{
			m_handle.promise().queue = &a_queue;
			a_queue.push(m_handle);
		}

		bool is_done() const noexcept
		{
			return m_handle.done();
		}

		decltype(auto) result()
			requires (!std::is_void_v<TValue>)
		{
			return *m_handle.promise().value;
		}

		awaiter operator co_await() && noexcept
		{
			return awaiter{ m_handle };
		}

	private:
		explicit task(std::coroutine_handle<promise_type> a_handle) noexcept
			: m_handle{ a_handle }
		{
		}

		void reset() noexcept
		{
			if (m_handle)
			{
				m_handle.destroy();
				m_handle = {};
			}
		}

		std::coroutine_handle<promise_type> m_handle;
	};
}
