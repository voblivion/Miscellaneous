#pragma once

#include <coroutine>
#include <deque>


namespace vob::misco
{
	class resume_queue
	{
	public:
		void push(std::coroutine_handle<> a_handle)
		{
			m_handles.push_back(a_handle);
		}

		void resume_one()
		{
			auto const handle = m_handles.front();
			m_handles.pop_front();
			handle.resume();
		}

		bool empty() const noexcept
		{
			return m_handles.empty();
		}

	private:
		std::deque<std::coroutine_handle<>> m_handles;
	};
}
