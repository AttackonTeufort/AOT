// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_NAV_HEAP_INCLUDED
    #endinput
#endif
#define _AOT_NAV_HEAP_INCLUDED

// AOT: the list a shortest-path search takes its next nav area from: a binary
// heap of [distance, area] rows, the nearest first. An area can be on it more
// than once; the search skips the old rows.
// Included from nav_distance.inc and nav_climb.inc.

void PushAotNavHeap(ArrayList heap, float distance, int area)
{
    int row[2];
    row[0] = view_as<int>(distance);
    row[1] = area;
    int index = heap.PushArray(row, 2);
    while (index > 0)
    {
        int parent = (index - 1) / 2;
        if (view_as<float>(heap.Get(parent, 0)) <= distance)
        {
            break;
        }
        heap.SwapAt(index, parent);
        index = parent;
    }
}

int PopAotNavHeap(ArrayList heap, float &distance)
{
    distance = heap.Get(0, 0);
    int area = heap.Get(0, 1);
    int last = heap.Length - 1;
    heap.SwapAt(0, last);
    heap.Erase(last);
    int index = 0;
    int count = heap.Length;
    int left = 1;
    while (left < count)
    {
        int child = left;
        if (left + 1 < count && view_as<float>(heap.Get(left + 1, 0)) < view_as<float>(heap.Get(left, 0)))
        {
            child = left + 1;
        }
        if (view_as<float>(heap.Get(index, 0)) <= view_as<float>(heap.Get(child, 0)))
        {
            break;
        }
        heap.SwapAt(index, child);
        index = child;
        left = index * 2 + 1;
    }
    return area;
}
