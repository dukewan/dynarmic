/* This file is part of the dynarmic project.
 * Copyright (c) 2021 MerryMage
 * SPDX-License-Identifier: 0BSD
 */

#pragma once

#include <array>
#include <cstring>

#include <mcl/stdint.hpp>

#include "dynarmic/frontend/A32/a32_location_descriptor.h"
#include "dynarmic/ir/location_descriptor.h"

namespace Dynarmic::Backend::Arm64 {

struct A32JitState {
    u32 cpsr_nzcv = 0;
    u32 cpsr_q = 0;
    u32 cpsr_jaifm = 0;
    u32 cpsr_ge = 0;

    u32 fpsr = 0;
    u32 fpsr_nzcv = 0;

    std::array<u32, 16> regs{};

    u32 upper_location_descriptor;

    alignas(16) std::array<u32, 64> ext_regs{};

    u32 exclusive_state = 0;

    /// Where the words are that a program reads with MRC p15, 0, Rt, c13, c0, OP2, by OP2: the
    /// same place in the state for every emulated core, for code that is the same for all of them
    std::array<const u32*, 8> thread_words{};

    /// The last exclusive write that later ones are compared with, and how many in a row were
    /// the same as it: see WaitsInPlace. (Behind everything the generated code knows the place
    /// of, stored code included.)
    u32 wait_matches = 0;
    u32 wait_others = 0;
    u32 wait_address = 0;
    u64 wait_expected = 0;
    u64 wait_value = 0;
    std::array<u32, 15> wait_regs{};
    std::array<u32, 64> wait_ext_regs{};

    /// Asked at every exclusive write that succeeded, with the registers in memory. True where
    /// the program has gone round the same short loop many times over, taking and giving back a
    /// lock, with nothing at all changed from one turn to the next: every register, the place and
    /// the values are the same, and the kernel was not called in between. It waits for something
    /// another emulated processor or an event has to bring, and while this one runs neither
    /// does. (The film player of several games has the main thread do this for as long as the
    /// next picture is not decoded, four million exclusive writes a second.)
    bool WaitsInPlace(u32 address, u64 expected, u64 value) {
        constexpr u32 TURNS = 64;
        constexpr u32 MOST_WRITES_A_TURN = 8;
        if (wait_address == address && wait_expected == expected && wait_value == value
            && std::memcmp(wait_regs.data(), regs.data(), sizeof(wait_regs)) == 0
            && std::memcmp(wait_ext_regs.data(), ext_regs.data(), sizeof(wait_ext_regs)) == 0) {
            wait_others = 0;
            if (++wait_matches < TURNS) {
                return false;
            }
            wait_matches = 0;
            return true;
        }
        if (++wait_others > MOST_WRITES_A_TURN) {
            wait_others = 0;
            wait_matches = 0;
            wait_address = address;
            wait_expected = expected;
            wait_value = value;
            std::memcpy(wait_regs.data(), regs.data(), sizeof(wait_regs));
            std::memcpy(wait_ext_regs.data(), ext_regs.data(), sizeof(wait_ext_regs));
        }
        return false;
    }

    u32 Cpsr() const;
    void SetCpsr(u32 cpsr);

    u32 Fpscr() const;
    void SetFpscr(u32 fpscr);

    IR::LocationDescriptor GetLocationDescriptor() const {
        return IR::LocationDescriptor{regs[15] | (static_cast<u64>(upper_location_descriptor) << 32)};
    }
};

}  // namespace Dynarmic::Backend::Arm64
