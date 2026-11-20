#pragma once

#include "../types.h"

template <TriCo K, TriCo V>
struct Map
{
    struct Entry
    {
        K key;
        V value;
    };

    Map() = default;
    ~Map()                                                      { ClearFree(); }

    const V*            Get(const K& key) const;
    V*                  Get(const K& key)                       { return const_cast<V*>(static_cast<const Map*>(this)->Get(key)); }

    V&                  FindOrAdd(const K& key);

    void                Insert(const K& key, const V& value)    { FindOrAdd(key) = value; }
    bool                Erase(const K& key);

    bool                Contains(const K& key) const            { return Get(key) != nullptr; }
    void                Clear()                                 { m_Entries.Clear(); }
    void                ClearFree()                             { m_Entries.ClearFree(); }
    void                Reserve(size_t cap)                     { m_Entries.Reserve(cap); }
    size_t              Size() const                            { return m_Entries.Size(); }
    bool                Empty() const                           { return m_Entries.Size() == 0; }

    Entry*              begin()                                 { return m_Entries.begin(); }
    const Entry*        begin() const                           { return m_Entries.begin(); }
    Entry*              end()                                   { return m_Entries.end(); }
    const Entry*        end() const                             { return m_Entries.end(); }

private:
    size_t              FindLowerBound(const K& key) const;

    Vector<Entry>       m_Entries;
};

template <TriCo K, TriCo V>
const V* Map<K, V>::Get(const K& key) const
{
    size_t idx = FindLowerBound(key);
    const size_t size = m_Entries.Size();

    if (idx < size)
    {
        const auto* data = m_Entries.Data();
        if (data[idx].key == key)
            return &data[idx].value;
    }
    return nullptr;
}

template <TriCo K, TriCo V>
V& Map<K, V>::FindOrAdd(const K& key)
{
    size_t idx = FindLowerBound(key);
    Entry* data = m_Entries.Data();

    if (idx < m_Entries.Size() && data[idx].key == key)
        return data[idx].value;

    m_Entries.Insert(idx, {key, V{}});
    return m_Entries.Data()[idx].value;
}

template <TriCo K, TriCo V>
bool Map<K, V>::Erase(const K& key)
{
    size_t idx = FindLowerBound(key);
    if (idx < m_Entries.Size() && m_Entries.Data()[idx].key == key) 
    {
        m_Entries.Erase(idx);
        return true;
    }
    return false;
}

template <TriCo K, TriCo V>
size_t Map<K, V>::FindLowerBound(const K& key) const
{
    const Entry* data = m_Entries.Data();
    size_t count = m_Entries.Size();

    if (count < 32)
    {
        size_t idx = 0;
        while (idx < count && data[idx].key < key)
            idx++;
        return idx;
    }

    size_t first = 0;
    while (count > 0) 
    {
        size_t step = count / 2;
        size_t mid = first + step;

        if (data[mid].key < key) 
        {
            first = mid + 1;
            count -= step + 1;
        } 
        else 
        {
            count = step;
        }
    }
    return first;
}