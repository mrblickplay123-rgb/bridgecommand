/*   Bridge Command 5.0 Ship Simulator
     Copyright (C) 2026 Bridge Command contributors

     This program is free software; you can redistribute it and/or modify
     it under the terms of the GNU General Public License version 2 as
     published by the Free Software Foundation

     This program is distributed in the hope that it will be useful,
     but WITHOUT ANY WARRANTY; without even the implied warranty of
     MERCHANTABILITY Or FITNESS For A PARTICULAR PURPOSE.  See the
     GNU General Public License For more details.

     You should have received a copy of the GNU General Public License along
     with this program; if not, write to the Free Software Foundation, Inc.,
     51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA. */

#ifndef __IRRLICHT_PTR_HPP_INCLUDED__
#define __IRRLICHT_PTR_HPP_INCLUDED__

#include <memory>

// Lightweight RAII ownership wrapper for Irrlicht IReferenceCounted objects.
// Does not pull in full irrlicht.h; works with any type providing grab()/drop().
struct IrrDropDeleter
{
    template <typename T>
    void operator()(T* ptr) const noexcept
    {
        if (ptr) {
            ptr->drop();
        }
    }
};

template <typename T>
using IrrUniquePtr = std::unique_ptr<T, IrrDropDeleter>;

// Takes ownership of an already-owned pointer (no grab()).
template <typename T>
inline IrrUniquePtr<T> adoptIrr(T* ptr) noexcept
{
    return IrrUniquePtr<T>(ptr);
}

// Acquires shared ownership by calling grab() before wrapping.
template <typename T>
inline IrrUniquePtr<T> retainIrr(T* ptr) noexcept
{
    if (ptr) {
        ptr->grab();
    }
    return IrrUniquePtr<T>(ptr);
}

#endif // __IRRLICHT_PTR_HPP_INCLUDED__
