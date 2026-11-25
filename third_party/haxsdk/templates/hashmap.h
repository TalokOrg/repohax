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
    explicit            HashMap(usize cap) { Reserve(cap); }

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

    void                Reserve(usize cap)
    {
        if (cap == 0)
            return;

        const usize slots = cap * 10 / 7 + 1;
        if (slots > m_Entries.Size())
            Grow(slots);
    }

    void                Clear()                                         { for (auto& e : m_Entries) e.State = SlotState::Empty; m_Count = 0; m_Used = 0; }
    void                ClearFree()                                     { m_Entries.ClearFree(); m_Count = 0; m_Used = 0; }
    usize               Size()      const                               { return m_Count; }

private:
    const Entry*        GetEntry(const K& key) const;
    Entry*              GetEntry(const K& key)                          { return const_cast<Entry*>(static_cast<const HashMap*>(this)->GetEntry(key)); }

    static usize        NextPowerOfTwo(usize n)                         { return n <= 16 ? 16 : std::bit_ceil(n); }

    void                Grow(usize newCap = 0);

    Vector<Entry>       m_Entries;
    usize               m_Count = 0;
    usize               m_Used = 0;
};

template <typename Container, typename EntryType>
void HashMapIterator<Container, EntryType>::SkipInvalid() 
{ 
    while (m_Ptr < m_End && m_Ptr->State != Container::SlotState::Occupied)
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

    const usize cap = m_Entries.Size();
    const usize mask = cap - 1;
    const usize hash = Hash(key);
    usize idx = hash & mask;
    usize firstDeleted = usize(-1);

    while (m_Entries[idx].State != SlotState::Empty)
    {
        if (m_Entries[idx].State == SlotState::Occupied)
        {
            if (m_Entries[idx].Key == key) 
            { 
                return m_Entries[idx].Value; 
            }
        }
        else if (firstDeleted == usize(-1))
        {
            firstDeleted = idx;
        }

        idx = (idx + 1) & mask;
    }

    const usize targetIdx = (firstDeleted != usize(-1)) ? firstDeleted : idx;
    auto& entry = m_Entries[targetIdx];

    if (firstDeleted == usize(-1))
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
    const usize cap = m_Entries.Size();
    if (cap == 0) return nullptr;

    const usize mask = cap - 1;
    usize idx = Hash(key) & mask;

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

template <TriCo K, TriCo V>
void HashMap<K, V>::Grow(usize newCap) 
{
    usize oldCap = m_Entries.Size();

    if (newCap == 0)
        newCap = (m_Count * 10 >= oldCap * 5) ? oldCap * 2 : oldCap;

    newCap = NextPowerOfTwo(newCap);
    usize mask = newCap - 1;

    Vector<Entry> oldEntries = std::move(m_Entries); 
    m_Entries.Resize(newCap);
    m_Count = 0;
    m_Used = 0;

    // Entry is trivially-copyable, so Vector<Entry>::Resize leaves the freshly
    // allocated slots uninitialized. Mark every slot Empty before rehashing.
    for (usize i = 0; i < newCap; ++i)
        m_Entries[i].State = SlotState::Empty;

    for (usize i = 0; i < oldCap; ++i) 
    {
        if (oldEntries[i].State == SlotState::Occupied) 
        {
            usize hash = Hash(oldEntries[i].Key);
            usize idx = hash & mask;

            while (m_Entries[idx].State != SlotState::Empty) 
                idx = (idx + 1) & mask;

            m_Entries[idx] = std::move(oldEntries[i]);
            m_Count++;
            m_Used++;
        }
    }
}