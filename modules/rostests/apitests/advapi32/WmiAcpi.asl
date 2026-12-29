/*
 * PROJECT:     ReactOS API tests
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     ACPI table with the device that the WmiAcpi test needs
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

/* For QEMU: compile the table and start the VM with -acpitable file=WmiAcpi.aml */
DefinitionBlock ("WmiAcpi.aml", "SSDT", 1, "ROSTST", "WMIACPI", 1)
{
    Scope (\_SB)
    {
        Device (WMIT)
        {
            Name (_HID, EisaId ("PNP0C14"))
            Name (_UID, 1)

            Name (_WDG, Buffer ()
            {
                /* 7c3a5c10-53d1-4e0a-9a41-6f0b8e2d1101, integers, 3 instances */
                0x10, 0x5c, 0x3a, 0x7c, 0xd1, 0x53, 0x0a, 0x4e,
                0x9a, 0x41, 0x6f, 0x0b, 0x8e, 0x2d, 0x11, 0x01,
                0x41, 0x41, 3, 0x00,
                /* 7c3a5c10-53d1-4e0a-9a41-6f0b8e2d1102, an expensive string */
                0x10, 0x5c, 0x3a, 0x7c, 0xd1, 0x53, 0x0a, 0x4e,
                0x9a, 0x41, 0x6f, 0x0b, 0x8e, 0x2d, 0x11, 0x02,
                0x41, 0x42, 1, 0x05,
                /* 7c3a5c10-53d1-4e0a-9a41-6f0b8e2d1103, methods */
                0x10, 0x5c, 0x3a, 0x7c, 0xd1, 0x53, 0x0a, 0x4e,
                0x9a, 0x41, 0x6f, 0x0b, 0x8e, 0x2d, 0x11, 0x03,
                0x42, 0x41, 1, 0x02,
                /* 7c3a5c10-53d1-4e0a-9a41-6f0b8e2d1104, event 0xBE */
                0x10, 0x5c, 0x3a, 0x7c, 0xd1, 0x53, 0x0a, 0x4e,
                0x9a, 0x41, 0x6f, 0x0b, 0x8e, 0x2d, 0x11, 0x04,
                0xbe, 0x00, 1, 0x08,
                /* 7c3a5c10-53d1-4e0a-9a41-6f0b8e2d1105, a package */
                0x10, 0x5c, 0x3a, 0x7c, 0xd1, 0x53, 0x0a, 0x4e,
                0x9a, 0x41, 0x6f, 0x0b, 0x8e, 0x2d, 0x11, 0x05,
                0x41, 0x43, 1, 0x00
            })

            Name (VALS, Package () { 0x100, 0x200, 0x300 })
            Name (TEXT, "Initial text")
            Name (COLL, 0)
            Name (EVEN, 0)
            Name (LAST, 0)
            Name (PAIR, Package () { 0, 0 })

            Method (WQAA, 1) { Return (DerefOf (Index (VALS, Arg0))) }
            Method (WSAA, 2)
            {
                CreateDWordField (Arg1, 0, NEWV)
                Store (NEWV, Index (VALS, Arg0))
            }

            Method (WCAB, 1) { Store (Arg0, COLL) }
            Method (WQAB, 1) { Return (TEXT) }
            Method (WSAB, 2) { Store (Arg1, TEXT) }

            Method (WQAC, 1) { Return (Package () { 0x11223344, "abc", Buffer () { 1, 2, 3 }, 0x55667788 }) }

            Method (WEBE, 1) { Store (Arg0, EVEN) }
            Method (_WED, 1)
            {
                Store (Arg0, Index (PAIR, 0))
                Store (LAST, Index (PAIR, 1))
                Return (PAIR)
            }

            /* 1 returns the input, 2 nothing, 3 raises the event, 4 the state */
            Method (WMBA, 3, Serialized)
            {
                If (LEqual (Arg1, 1)) { Return (Arg2) }
                If (LEqual (Arg1, 3))
                {
                    CreateDWordField (Arg2, 0, INPV)
                    Store (INPV, LAST)
                    Notify (WMIT, 0xbe)
                }
                If (LEqual (Arg1, 4))
                {
                    Store (COLL, Index (PAIR, 0))
                    Store (EVEN, Index (PAIR, 1))
                    Return (PAIR)
                }
                Return (Zero)
            }
        }
    }
}
