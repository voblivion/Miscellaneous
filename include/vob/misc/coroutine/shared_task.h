#pragma once

#include "vob/misc/coroutine/async_value.h"
#include "vob/misc/coroutine/task.h"

#include <coroutine>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>
#include <variant>


namespace vob::misco
{
	template <typename TValue = void>
	class shared_task
	{
		using stored_value = std::conditional_t<std::is_void_v<TValue>, std::monostate, TValue>;

		struct shared_state
		{
			explicit shared_state(task<TValue> a_task)
				: m_task{ std::move(a_task) }
			{
			}

			task<TValue> m_task;
			async_value<stored_value> m_result;
			std::optional<task<>> m_runner;
		};

	public:
		class awaiter
		{
		public:
			explicit awaiter(std::shared_ptr<shared_state> a_sharedState) noexcept
				: m_sharedState{ std::move(a_sharedState) }
			{
			}

			bool await_ready() const noexcept
			{
				return m_sharedState->m_result.has_value();
			}

			template <typename TPromise>
			void await_suspend(std::coroutine_handle<TPromise> a_handle)
			{
				if (!m_sharedState->m_runner.has_value())
				{
					m_sharedState->m_runner.emplace(run(*m_sharedState));
					m_sharedState->m_runner->start(*a_handle.promise().queue);
				}

				m_sharedState->m_result.operator co_await().await_suspend(a_handle);
			}

			decltype(auto) await_resume() const
			{
				if constexpr (!std::is_void_v<TValue>)
				{
					return m_sharedState->m_result.value();
				}
			}

		private:
			std::shared_ptr<shared_state> m_sharedState;
		};

		explicit shared_task(task<TValue> a_task)
			: m_state{ std::make_shared<shared_state>(std::move(a_task)) }
		{
		}

		awaiter operator co_await() const noexcept
		{
			return awaiter{ m_state };
		}

	private:
		static task<> run(shared_state& a_sharedState)
		{
			if constexpr (std::is_void_v<TValue>)
			{
				co_await std::move(a_sharedState.m_task);
				a_sharedState.m_result.set(std::monostate{});
			}
			else
			{
				a_sharedState.m_result.set(co_await std::move(a_sharedState.m_task));
			}
		}

		std::shared_ptr<shared_state> m_state;
	};

	template <typename TValue>
	shared_task<TValue> split(task<TValue> a_task)
	{
		return shared_task<TValue>{ std::move(a_task) };
	}
}
