/* SPDX-License-Identifier: Apache-2.0 */
/* The login tokens a person asked to be remembered (TokenVault), one per device's address ("192.168.1.20:1209"), encrypted by
 * the system for this person alone; both apps use it.
 *
 *   Windows   the Data Protection API: only the same Windows account on the same PC opens it. In the settings, under
 *             tokens/, by the address's hash
 *   Android   AES-GCM with a key made in Android's Keystore, which never leaves the phone, in the app's folder that is
 *             left out of backups (EvreTokens.java)
 *   Linux     none: without a new library there is no place as safe, so the apps do not offer it
 *
 * Nothing is remembered unless the person ticks it, and only once the device has taken the token; a device that refuses it
 * (not one that is silent) has it dropped. A token is never written to the Log. The address is part of what is
 * encrypted, so an entry copied to another address does not open. */
#pragma once

#include <QString>

class TokenVault {
public:
	virtual ~TokenVault() = default;
	/* false: the system did not take it, nothing is kept */
	virtual bool put(const QString &place, const QString &token) = 0;
	/* empty: none, or one this account or phone cannot open any more */
	virtual QString get(const QString &place) = 0;
	virtual bool has(const QString &place) = 0;
	virtual void drop(const QString &place) = 0;

	static QString place(const QString &host, int port);
	/* the system's; nullptr where there is none. A test's stand-in goes before it */
	static TokenVault *current();
	static TokenVault *system();
	static void setForTests(TokenVault *vault, bool none = false); /* none: as where there is no vault */
};
