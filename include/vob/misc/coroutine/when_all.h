#pragma once

#include "vob/misc/coroutine/resume_queue.h"
#include "vob/misc/coroutine/task.h"

#include <coroutine>
#include <cstddef>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>


namespace vob::misco
{
	namespace detail
	{
		template <typename TAwaitable>
		using await_result_t = decltype(std::declval<TAwaitable&&>().operator co_await().await_resume());

		template <typename TAwaitable>
		using when_all_storage_t = std::conditional_t<
			std::is_void_v<await_result_t<TAwaitable>>,
			std::monostate,
			std::optional<std::remove_cvref_t<await_result_t<TAwaitable>>>>;

		struct when_all_state
		{
			std::size_t remaining = 0;
			std::coroutine_handle<> parent;
			resume_queue* queue = nullptr;
		};

		template <typename TAwaitable>
		task<> when_all_run(TAwaitable& a_awaitable, when_all_storage_t<TAwaitable>& a_storage, when_all_state& a_state)
		{
			if constexpr (std::is_void_v<await_result_t<TAwaitable>>)
			{
				co_await std::move(a_awaitable);
			}
			else
			{
				a_storage.emplace(co_await std::move(a_awaitable));
			}

			if (--a_state.remaining == 0)
			{
				a_state.queue->push(a_state.parent);
			}
		}

		template <typename TStorage>
		auto when_all_take(TStorage& a_storage)
		{
			if constexpr (std::is_same_v<TStorage, std::monostate>)
			{
				return std::tuple<>{};
			}
			else
			{
				return std::make_tuple(std::move(*a_storage));
			}
		}

		template <typename... TAwaitables>
		class [[nodiscard]] when_all_awaitable
		{
		public:
			template <typename... TArgs>
			explicit when_all_awaitable(TArgs&&... a_awaitables)
				: m_awaitables{ std::forward<TArgs>(a_awaitables)... }
			{
			}

			bool await_ready() const noexcept
			{
				return sizeof...(TAwaitables) == 0;
			}

			template <typename TPromise>
			void await_suspend(std::coroutine_handle<TPromise> a_parent)
			{
				m_state.remaining = sizeof...(TAwaitables);
				m_state.parent = a_parent;
				m_state.queue = a_parent.promise().queue;
				m_runners.reserve(sizeof...(TAwaitables));
				start_runners(std::index_sequence_for<TAwaitables...>{});
			}

			auto await_resume()
			{
				return take_results(std::index_sequence_for<TAwaitables...>{});
			}

			auto operator co_await() && noexcept
			{
				return std::move(*this);
			}

		private:
			template <std::size_t... t_indices>
			void start_runners(std::index_sequence<t_indices...>)
			{
				(start_runner(when_all_run<TAwaitables>(
					 std::get<t_indices>(m_awaitables), std::get<t_indices>(m_storages), m_state)),
				 ...);
			}

			void start_runner(task<> a_runner)
			{
				m_runners.push_back(std::move(a_runner));
				m_runners.back().start(*m_state.queue);
			}

			template <std::size_t... t_indices>
			auto take_results(std::index_sequence<t_indices...>)
			{
				return std::tuple_cat(when_all_take(std::get<t_indices>(m_storages))...);
			}

			std::tuple<TAwaitables...> m_awaitables;
			std::tuple<when_all_storage_t<TAwaitables>...> m_storages;
			when_all_state m_state;
			std::vector<task<>> m_runners;
		};
	}

	template <typename... TAwaitables>
	[[nodiscard]] auto when_all(TAwaitables&&... a_awaitables)
	{
		return detail::when_all_awaitable<std::decay_t<TAwaitables>...>{ std::forward<TAwaitables>(a_awaitables)... };
	}
}
