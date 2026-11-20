#pragma once

#include "../types.h"
#include "../hash.h"

#include "vector.h"

#include <bit>

template <typename Container, typename EntryType>
struct HashMapIterator
{
    HashMapIterator(EntryType* ptr, EntryType* end) : m_Ptr(ptr), m_End(end) { SkipInvalid(); }

    EntryType&          operator*()  const                              { return *m_Ptr; }
    EntryType*          operator->() const                              { return m_Ptr; }

    HashMapIterator&    operator++()                                    { m_Ptr++; SkipInvalid(); return *this; }

    bool                operator==(const HashMapIterator& other) const  { return m_Ptr == other.m_Ptr; }
    bool                operator!=(const HashMapIterator& other) const  { return m_Ptr != other.m_Ptr; }

    void                SkipInvalid();

    EntryType* m_Ptr;
    EntryType* m_End;
};

template <TriCo K, TriCo V>
struct HashMap
{
    enum class SlotState : u8 { Empty, Occupied, Deleted };

    struct Entry
    {
        K Key;
        V Value;
    private:
        SlotState State = SlotState::Empty;

        friend struct HashMap<K, V>;
        friend struct HashMapIterator<HashMap, Entry>;
        friend struct HashMapIterator<const HashMap, const Entry>;
    };

    using Iterator = HashMapIterator<HashMap, Entry>;
    using ConstIterator = HashMapIterator<const HashMap, const Entry>;

                        HashMap() = default;
                        HashMap(size_t cap) { Reserve(cap); }
                        ~HashMap() { ClearFree(); }

    Iterator            begin()                                         { return Iterator(m_Entries.begin(), m_Entries.end()); }
    Iterator            end()                                           { return Iterator(m_Entries.end(), m_Entries.end()); }

    ConstIterator       begin() const                                   { return ConstIterator(m_Entries.begin(), m_Entries.end()); }
    ConstIterator       end() const                                     { return ConstIterator(m_Entries.end(), m_Entries.end()); }

    V&                  operator[](const K& key)                        { return FindOrAdd(key); }

    const V*            Get(const K& key) const;
    V*                  Get(const K& key)                               { return const_cast<V*>(static_cast<const HashMap*>(this)->Get(key)); }

    V&                  FindOrAdd(const K& key);

    void                Insert(const K& key, const V& value)            { FindOrAdd(key) = value; }
    bool                Erase(const K& key);

    void                Reserve(size_t cap)                             { if (cap > m_Entries.Size()) Grow(cap); }

    void                Clear()                                         { for (auto& e : m_Entries) e.State = SlotState::Empty; m_Count = 0; m_Used = 0; }
    void                ClearFree()                                     { m_Entries.ClearFree(); m_Count = 0; m_Used = 0; }
    size_t              Size()      const                               { return m_Count; }

private:
    const Entry*        GetEntry(const K& key) const;
    Entry*              GetEntry(const K& key)                          { return const_cast<Entry*>(static_cast<const HashMap*>(this)->GetEntry(key)); }

    void                Grow(size_t newCap = 0);

    Vector<Entry>       m_Entries;
    size_t              m_Count = 0;
    size_t              m_Used = 0;
};

template <typename Container, typename EntryType>
void HashMapIterator<Container, EntryType>::SkipInvalid() 
{ 
    while (m_Ptr < m_End && (u8)m_Ptr->State != 1)
        m_Ptr++;
}

template <TriCo K, TriCo V>
const V* HashMap<K,V>::Get(const K& key) const
{
    const Entry* entry = GetEntry(key);
    return entry == nullptr ? nullptr : &entry->Value;
}

template <TriCo K, TriCo V>
V& HashMap<K,V>::FindOrAdd(const K& key) 
{
    if ((m_Used + 1) * 10 >= m_Entries.Size() * 7)
    {
        Grow();
    }

    const size_t cap = m_Entries.Size();
    const size_t mask = cap - 1;
    const size_t hash = Hash(key);
    size_t idx = hash & mask;
    size_t firstDeleted = size_t(-1);

    while (m_Entries[idx].State != SlotState::Empty)
    {
        if (m_Entries[idx].State == SlotState::Occupied)
        {
            if (m_Entries[idx].Key == key) 
            { 
                return m_Entries[idx].Value; 
            }
        }
        else if (firstDeleted == size_t(-1))
        {
            firstDeleted = idx;
        }

        idx = (idx + 1) & mask;
    }

    const size_t targetIdx = (firstDeleted != size_t(-1)) ? firstDeleted : idx;
    auto& entry = m_Entries[targetIdx];

    if (firstDeleted == size_t(-1))
        m_Used++;

    entry.Key = key;
    entry.State = SlotState::Occupied;
    entry.Value = V{};
    m_Count++;

    return entry.Value;
}

template <TriCo K, TriCo V>
bool HashMap<K, V>::Erase(const K& key)
{
    if (Entry* entry = GetEntry(key))
    {
        entry->State = SlotState::Deleted;
        m_Count--;
        return true;
    }
    return false;
}

template <TriCo K, TriCo V>
const typename HashMap<K,V>::Entry* HashMap<K,V>::GetEntry(const K& key) const
{
    const size_t cap = m_Entries.Size();
    if (cap == 0) return nullptr;

    const size_t mask = cap - 1;
    size_t idx = Hash(key) & mask;

    // В линейном пробировании Empty — это сигнал остановки.
    // Если таблица не забита на 100%, мы всегда упремся в Empty либо найдем ключ.
    while (m_Entries[idx].State != SlotState::Empty)
    {
        if (m_Entries[idx].State == SlotState::Occupied && m_Entries[idx].Key == key)
        {
            return &m_Entries[idx];
        }
        idx = (idx + 1) & mask;
    }

    return nullptr;
}

inline size_t NextPowerOfTwo(size_t n) 
{
    if (n <= 16) return 16;
    return std::bit_ceil(n);
}

template <TriCo K, TriCo V>
void HashMap<K, V>::Grow(size_t newCap) 
{
    size_t oldCap = m_Entries.Size();

    if (newCap == 0)
        newCap = (m_Count * 10 >= oldCap * 5) ? oldCap * 2 : oldCap;

    newCap = NextPowerOfTwo(newCap);
    size_t mask = newCap - 1;

    Vector<Entry> oldEntries = std::move(m_Entries); 
    m_Entries.Resize(newCap);
    m_Count = 0;
    m_Used = 0;

    for (size_t i = 0; i < newCap; ++i)
        m_Entries[i].State = SlotState::Empty;

    for (size_t i = 0; i < oldCap; ++i) 
    {
        if (oldEntries[i].State == SlotState::Occupied) 
        {
            size_t hash = Hash(oldEntries[i].Key);
            size_t idx = hash & mask;

            while (m_Entries[idx].State != SlotState::Empty) 
                idx = (idx + 1) & mask;

            m_Entries[idx] = std::move(oldEntries[i]);
            m_Count++;
            m_Used++;
        }
    }
}