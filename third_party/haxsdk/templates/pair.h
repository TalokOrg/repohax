#pragma once

#include "../types.h"

template <TriCo T1, TriCo T2>
struct Pair
{
    bool                    operator==(const Pair<T1, T2>& o) const { return First == o.First && Second == o.Second; }

    T1                      First;
    T2                      Second;
};