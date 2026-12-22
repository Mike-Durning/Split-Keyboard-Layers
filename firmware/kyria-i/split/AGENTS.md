# Wired split

Inherits ../AGENTS.md. link.h is the application interface. link.c owns the primary poll and remote response schedule. reliable.c owns acknowledgement and replay rules. pages.c transports completed metrics on demand. packet.c owns framing. pio.c owns UART setup and the ring. turn.c owns the helper state machine and three chained DMA channels. Only pio.c uses turn.h.

The interrupt drains bytes and acknowledges completed hardware handoffs. Preserve both eight-word FIFOs. Do not restart RX in the normal completion interrupt. Never send spontaneously on the remote, or let a page delay a waiting edge. Check tests/pair.py, tests/pio.py and electrical behavior on both hands after protocol changes. Both halves need matching firmware.

D reserves opcode zero for a 28-byte options exchange, acknowledged by a matching valid response. Keep settings and fallback speed negotiation distinct. Preserve UPDATE priority over diagnostics and the 7-bit page range. Confirm both profiles after reconnect.

link.c owns one boot negotiation on the primary after initial SETTINGS confirmation at 230400. A detach clears that attempt and restores the base rate until explicit selection or reboot. Run pair.py for both USB orientations with and without lost-ack.

anchor.h packs elapsed times into unused CHANGE payload bits only on a requested TIMED update. turn.c captures the request boundary in SRAM. pio.c publishes it to the link. Use the matching peer RX boundary and preserve the scan stamp through retries. Never change input delivery when an offset is missing. pages.c responds to the catalog capability query. Test both orientations, wrap, corruption and loss.

TX releases GP1 before flag 4. DMA clears only the DRIVE bits, samples TIMERAWL and writes flag 5. The gate waits for that fence before enabling weak high bias and signaling 6 to RX. CPU notification is last. Keep the command, mask and timestamp independent of every payload. The driver stays at receive strength during an unfinished abort. Check pio.py, turn_image.py and reply_race.py together.

offer.h defines the temporary state owned by the primary link. link_prepare_offer checks a compatible peer via the ordinary page mechanism, sends one 22-byte OPTIONS value through the existing retry path and waits for a valid ticket reply. link_finish_offer commits or restores. Peer-loss exit masks the first returning held snapshot until release. Check pair.py for abandonment, resync and escape.
