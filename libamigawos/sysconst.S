/* ciaa, ciab, custom and AbsExecBase are objects AT these addresses, not
 * variables holding the addresses.  The SDK headers say so:
 *
 *   hardware/cia.h:25       extern struct CIA ciaa, ciab;
 *   hardware/custom.h:21    extern struct Custom custom;
 *
 * and classic amiga.lib makes AbsExecBase an absolute symbol at 4, so that
 * "extern struct ExecBase *AbsExecBase;" reads SysBase out of location 4.
 * Defining them in C as "const ULONG custom = 0xdff000;" gave four .rodata
 * variables instead, so custom.intenar reached the variable rather than the
 * chipset and AbsExecBase yielded 4 rather than SysBase.
 *
 * An absolute symbol assignment emits no relocation of its own.  A C
 * reference to one goes through a .got2 entry as R_PPC_ADDR32, and the
 * concern was that -mrelocatable's .fixup pass adds the load delta to every
 * .got2 entry and would corrupt an absolute address.  Verified on hardware
 * 29 Nov 2026 that it does not: a probe symbol defined this way at 4
 * resolved to 0x4 and the pointer read through it was SysBase exactly.
 */

	.globl	ciaa
	.globl	ciab
	.globl	custom
	.globl	AbsExecBase

	ciaa		= 0xbfe001
	ciab		= 0xbfd000
	custom		= 0xdff000
	AbsExecBase	= 4
