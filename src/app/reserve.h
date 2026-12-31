#pragma once
// "Room for one more" reservation with geometric growth. reserve(size() + 1) on every insertion forces the vector to
// reallocate on every turn (quadratic cost); here it reallocates only when capacity runs out, doubling it. May throw
// std::bad_alloc WITHOUT having modified the vector: it is called before touching the queue, animation and history.
#include <algorithm>
#include <cstddef>
#include <vector>

template <class T> void reserveOneMore(std::vector<T>& v) {
    if (v.size() < v.capacity()) return;
    v.reserve(std::max<std::size_t>(16, v.capacity() * 2));
}
