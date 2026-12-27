/* SPDX-License-Identifier: GPL-3.0-only */
/* the QR code HOME held for 5 s shows: 29 x 29 modules, a row a word, bit 28 the left one */
#pragma once
#define QR_N 29u
static const uint32_t QR[QR_N] = {
    0x1FDDE87Fu, 0x1050E641u, 0x1751C65Du, 0x174E6F5Du, 0x1756A65Du, 0x104CC841u,
    0x1FD5557Fu, 0x00034100u, 0x13F6FF97u, 0x031042B6u, 0x19E04D04u, 0x1AAA6979u,
    0x08F5C741u, 0x1287007Fu, 0x1AE16F45u, 0x111AD2E5u, 0x16652728u, 0x19190A36u,
    0x1B6CD619u, 0x1D1AB04Cu, 0x187885FEu, 0x001C9D18u, 0x1FD6B358u, 0x10599712u,
    0x1759BBFAu, 0x17535702u, 0x174614B7u, 0x1042629Du, 0x1FD71FC0u,
};
