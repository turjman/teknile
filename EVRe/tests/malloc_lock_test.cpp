/* SPDX-License-Identifier: Apache-2.0 */
/*
 * malloc_lock_test.cpp: lib/ports/stm32h7/malloc_lock.c on a PC, with a BASEPRI of its own.
 *
 * newlib asks for a lock that one thread may take again while it holds it: realloc and memalign call malloc inside
 * their own lock. After the last unlock BASEPRI is what it was before the first lock, or every interrupt the lock
 * masks stays masked for good.
 *
 * run_lib_tests.py writes the three headers malloc_lock.c includes (sys/reent.h, cmsis_gcc.h, stm32h7xx.h) into a
 * folder of its own; they call the functions below.
 */
#include <stdint.h>
#include <stdio.h>

static uint32_t basepri = 0;

uint32_t __get_BASEPRI(void) {
	return basepri;
}
void __set_BASEPRI(uint32_t value) {
	basepri = value;
}
/* as the core's BASEPRI_MAX: it only ever masks more (0 masks nothing; a lower value masks more) */
void __set_BASEPRI_MAX(uint32_t value) {
	if (value != 0 && (basepri == 0 || value < basepri)) {
		basepri = value;
	}
}

#include "../lib/ports/stm32h7/malloc_lock.c"

static int failed = 0;

static void check(bool ok, const char *what) {
	printf("%s %s\n", ok ? "PASS" : "FAIL", what);
	failed += ok ? 0 : 1;
}

int main() {
	const uint32_t mask = MALLOC_BASEPRI_MASK;

	__malloc_lock(nullptr);
	const bool held = basepri == mask;
	__malloc_unlock(nullptr);
	check(held && basepri == 0, "malloc: masked while it holds the lock, nothing masked after it");

	__malloc_lock(nullptr); /* realloc */
	__malloc_lock(nullptr); /* the malloc inside it */
	__malloc_unlock(nullptr);
	const bool still = basepri == mask;
	__malloc_unlock(nullptr);
	check(still, "realloc: still masked after the malloc inside it");
	check(basepri == 0, "realloc: nothing masked after it");

	basepri = 0x40; /* the caller masks some interrupts itself */
	__malloc_lock(nullptr);
	__malloc_lock(nullptr);
	const bool more = basepri == mask;
	__malloc_unlock(nullptr);
	__malloc_unlock(nullptr);
	check(more && basepri == 0x40, "a caller's own mask is back after the last unlock");
	return failed ? 1 : 0;
}
