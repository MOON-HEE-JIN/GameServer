#pragma once

#include <vector>
#include <unordered_map>
#include <functional>

template <typename T, typename Hash = std::hash<T>>
class CTVector
{
public:
	CTVector() {};
	~CTVector() {};

private:
	std::vector<T> m_vec;
	std::unordered_map<T, int, Hash> m_map;

public:
	const std::vector<T>& GetVector() { return m_vec; }

	bool Contains(const T& _value) const { return m_map.find(_value) != m_map.end(); }

	int GetSize() { return static_cast<int>(m_vec.size()); }

	bool Add(T& _value)
	{
		if (m_map.find(_value) != m_map.end())
			return false;

		int index = static_cast<int>(m_vec.size());

		m_vec.push_back(_value);
		m_map.emplace(_value, index);

		return true;
	}
	bool Remove(T& _value)
	{
		if (m_vec.empty())
			return false;

		auto it = m_map.find(_value);
		if (it == m_map.end())
			return false;

		int index = it->second;

		if (index < 0 || index >= static_cast<int>(m_vec.size()) || m_vec[index] != _value)
			return false;

		int lastIndex = static_cast<int>(m_vec.size()) - 1;

		if (index != lastIndex)
		{
			T pEnd = m_vec[lastIndex];

			m_vec[index] = pEnd;
			m_map[pEnd] = index;
		}

		m_vec.pop_back();
		m_map.erase(it);

		return true;
	}
};
