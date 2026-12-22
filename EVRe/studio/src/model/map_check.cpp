/* SPDX-License-Identifier: Apache-2.0 */
/* The checks of a map (checkMap in device_map.h): what the map editor lists
 * under the registers, errors first. */
#include "model/device_map.h"
#include "model/map_export.h"

#include "evre/registers.h"

#include <QMap>
#include <QObject>
#include <algorithm>

QVector<MapIssue> checkMap(const DeviceMap &map) {
	QVector<MapIssue> issues;
	auto error = [&](int reg, const QString &text) { issues.push_back({ reg, true, text }); };
	auto warning = [&](int reg, const QString &text) { issues.push_back({ reg, false, text }); };

	if (!map.format.startsWith(QLatin1String("evre-map/")))
		warning(-1, QObject::tr("format \"%1\" is not an EVRe map format").arg(map.format));
	if ((map.usbVid == 0) != (map.usbPid == 0)) warning(-1, QObject::tr("usb: a vendor or a product ID alone"));
	if (map.slave == 0)
		error(-1, QObject::tr("slave 0 is the broadcast address, which no device answers: a device has 1 to 255"));

	/* "auto_send": the limits are checked by the rates they leave, not by their numbers alone: 125 divides 8000 and
	 * leaves none, 3000 divides nothing and leaves seven */
	const MapProtocol &protocol = map.protocol;
	bool limitsInRange = true;
	for (const auto &[key, hz] : { std::pair{ QStringLiteral("max_hz"), protocol.autoSendMaxHz },
				 std::pair{ QStringLiteral("tick_hz"), protocol.autoSendTickHz } })
		if (hz != 0 && (hz < evre::AUTO_SEND_MIN_HZ || hz > evre::AUTO_SEND_BASE_HZ)) {
			error(-1, QObject::tr("auto_send: %1 %2 is out of range (40 to 8000)").arg(key).arg(hz));
			limitsInRange = false;
		}
	if (limitsInRange && protocol.autoSendLimited()) {
		const std::vector<int> rates = evre::autoSendRatesFor(protocol.autoSendMaxHz, protocol.autoSendTickHz);
		if (protocol.autoSendMax() > protocol.autoSendTick())
			error(-1, QObject::tr("auto_send: max_hz %1 is above tick_hz %2: a device sends at most one frame a tick")
					.arg(protocol.autoSendMax()).arg(protocol.autoSendTick()));
		else if (rates.empty())
			error(-1, QObject::tr("auto_send: no offered rate has a period of whole ticks at tick_hz %1 (8000 for a timer, "
					"1000 for a 1 ms loop)").arg(protocol.autoSendTick()));
		/* the top offered is the highest rate at or below max_hz: a max_hz between two rates reads as a promise the
		 * list does not keep. At or above the protocol's 4000 Hz a device only makes more than is asked of it (8000 /
		 * 8000 is a timer's): no warning */
		else if (protocol.autoSendMaxHz && protocol.autoSendMaxHz != rates.front()
				&& protocol.autoSendMaxHz < evre::AUTO_SEND_BASE_HZ / evre::AUTO_SEND_DIVIDERS[0])
			warning(-1, QObject::tr("auto_send: max_hz %1 is not a rate the Studio offers; the top rate offered is %2 Hz")
					.arg(protocol.autoSendMaxHz).arg(rates.front()));
	}

	QMap<QString, int> names;
	for (int i = 0; i < map.regs.size(); i++) {
		const RegDef &def = map.regs[i];
		if (def.name.trimmed().isEmpty()) error(i, QObject::tr("%1 has no name").arg(addrText(def.addr)));
		else if (names.contains(def.name))
			error(i, QObject::tr("the name %1 is also %2's").arg(def.name, addrText(map.regs[names[def.name]].addr)));
		else names.insert(def.name, i);

		if (def.size < 1) error(i, QObject::tr("%1: a size of at least 1 byte is needed").arg(def.name));
		if (int(def.addr) + def.size > 0x10000) error(i, QObject::tr("%1 ends past address 0xFFFF").arg(def.name));
		if (def.scale == 0) error(i, QObject::tr("%1: a scale of 0 shows every value as 0").arg(def.name));
		if (def.danger && !def.rw) warning(i, QObject::tr("%1: \"danger\" on a read-only register").arg(def.name));
		if (def.write != WriteKind::Normal && !def.rw)
			warning(i, QObject::tr("%1: a write behaviour on a read-only register").arg(def.name));
		if (def.write == WriteKind::WriteOneToClear && !(def.isNumeric() && def.type != RegType::F32))
			error(i, QObject::tr("%1: write-1-to-clear needs an integer type").arg(def.name));
		if (!def.readable && (!def.special.isEmpty() || !def.enumValues.isEmpty() || !def.fields.isEmpty()))
			warning(i, QObject::tr("%1: names for values of a register that is never read").arg(def.name));

		const bool integer = def.isNumeric() && def.type != RegType::F32;
		if (!def.fields.isEmpty() && !integer)
			error(i, QObject::tr("%1: bit fields need an integer type").arg(def.name));
		if (!def.enumValues.isEmpty() && !integer)
			warning(i, QObject::tr("%1: value names on a %2 register").arg(def.name, typeName(def.type)));
		if (!def.special.isEmpty() && !def.isNumeric())
			error(i, QObject::tr("%1: special values need a number type").arg(def.name));
		if (def.hasMin() && def.hasMax() && def.min > def.max)
			error(i, QObject::tr("%1: min is above max").arg(def.name));
		if (def.hasDefault() && !limitProblem(def, def.defaultValue).isEmpty())
			warning(i, QObject::tr("%1: the default is %2").arg(def.name, limitProblem(def, def.defaultValue)));

		const int bits = 8 * def.size;
		quint64 taken = 0;
		for (const BitField &field : def.fields) {
			if (field.name.trimmed().isEmpty()) warning(i, QObject::tr("%1: a field without a name").arg(def.name));
			if (field.lsb < 0 || field.lsb + field.width > bits) {
				error(i, QObject::tr("%1: field %2 goes past bit %3").arg(def.name, field.name).arg(bits - 1));
				continue;
			}
			if (!def.rw && (field.access == FieldAccess::ReadWrite || field.access == FieldAccess::WriteOneToClear))
				warning(i, QObject::tr("%1: field %2 is writable in a read-only register").arg(def.name, field.name));
			const quint64 mask = bitMask(field.width) << field.lsb;
			if (taken & mask) warning(i, QObject::tr("%1: field %2 shares bits with another field").arg(def.name, field.name));
			taken |= mask;
		}
	}

	/* what EVRe Guard's table would make of the registers a host writes in the device bank (exportGuard): its export
	 * errors, and where it takes another value than the map's (a limit past the type or between raw steps) */
	for (int i = 0; i < map.regs.size(); i++) {
		const RegDef &def = map.regs[i];
		const bool reserved = def.addr >= 0xA000 && def.addr <= 0xA105;
		if ((def.clamps || def.closed || def.reservedZero) && reserved)
			warning(i, QObject::tr("%1: \"past_limits\", \"closed\" or \"reserved_zero\" in the reserved bank: EVRe Guard's "
					"table leaves that bank to the library, so it does nothing on the device").arg(def.name));
		if (!hostWrites(def) || reserved) continue;
		if (def.clamps && !def.hasMin() && !def.hasMax())
			warning(i, QObject::tr("%1: \"past_limits\": \"clamp\" without min or max: there is nothing to clamp to").arg(def.name));
		const GuardEntry entry = guardEntry(def);
		for (const QString &text : entry.errors) error(i, text);
		for (const QString &text : entry.warnings) warning(i, text);
	}

	/* registers that share bytes: by address, each against the ones after it that start inside it */
	QVector<int> order(map.regs.size());
	for (int i = 0; i < order.size(); i++) order[i] = i;
	std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return map.regs[a].addr < map.regs[b].addr; });
	for (int k = 0; k < order.size(); k++) {
		const RegDef &a = map.regs[order[k]];
		for (int m = k + 1; m < order.size(); m++) {
			const RegDef &b = map.regs[order[m]];
			if (int(b.addr) >= int(a.addr) + a.size) break;
			warning(order[m], QObject::tr("%1 overlaps %2 (%3)").arg(b.name, a.name, addrText(a.addr)));
		}
	}
	/* a gap between two registers a host writes, in the device bank, with no register in it: a device with EVRe
	 * Guard refuses a block write across it (no entry covers its bytes) */
	for (int k = 0; k + 1 < order.size(); k++) {
		const RegDef &a = map.regs[order[k]], &b = map.regs[order[k + 1]];
		const int gapStart = int(a.addr) + a.size, gapEnd = int(b.addr);
		const bool login = map.loginAddr && gapStart < map.loginAddr + map.loginSize && map.loginAddr < gapEnd;
		if (gapStart >= gapEnd || a.addr < 0xD000 || gapEnd > 0xE000 || login || !hostWrites(a) || !hostWrites(b)) continue;
		warning(order[k + 1], QObject::tr("%1 .. %2, between %3 and %4, is no register: a device with EVRe Guard refuses a "
				"block write across it. Declare it as a bytes register if such a write must pass")
				.arg(addrText(uint16_t(gapStart)), addrText(uint16_t(gapEnd - 1)), a.name, b.name));
	}

	/* Fast EVRe's streams (docs/MAP_FORMAT.md): each a window of the device bank no register and no other window
	 * shares, big enough for the block's header and one record, with the registers it names */
	QMap<QString, int> streamNames;
	for (int s = 0; s < map.streams.size(); s++) {
		const StreamDef &stream = map.streams[s];
		const QString name = stream.name.trimmed().isEmpty() ? QObject::tr("stream %1").arg(s + 1) : stream.name;
		auto streamError = [&](const QString &text) { error(-1, QObject::tr("stream %1: %2").arg(name, text)); };
		if (stream.name.trimmed().isEmpty()) streamError(QObject::tr("it has no name"));
		else if (names.contains(stream.name) || streamNames.contains(stream.name))
			streamError(QObject::tr("the name is also a register's or another stream's"));
		else streamNames.insert(stream.name, s);
		const int first = stream.addr, end = int(stream.addr) + stream.size; /* end: the first address after it */
		if (first < 0xD000 || end > 0xE000 || stream.size < 1)
			streamError(QObject::tr("its window %1, %2 bytes, is not inside the device bank 0xD000..0xDFFF")
					.arg(addrText(stream.addr)).arg(stream.size));
		if (stream.channels.isEmpty()) streamError(QObject::tr("it has no channel"));
		else if (stream.size < 8 + stream.recordSize())
			streamError(QObject::tr("its window of %1 bytes holds no block: the header's 8 bytes and one record of %2")
					.arg(stream.size).arg(stream.recordSize()));
		if (!(stream.rate > 0)) streamError(QObject::tr("a rate above 0 records a second is needed"));
		QMap<QString, int> channelNames;
		for (const StreamChannel &channel : stream.channels) {
			if (channel.name.trimmed().isEmpty()) streamError(QObject::tr("a channel has no name"));
			else if (channelNames.contains(channel.name))
				streamError(QObject::tr("the channel name %1 is used twice").arg(channel.name));
			channelNames.insert(channel.name, 1);
			if (channel.type == RegType::Bytes)
				streamError(QObject::tr("channel %1: a channel is a number, never bytes").arg(channel.name));
			if (channel.scale == 0) streamError(QObject::tr("channel %1: a scale of 0 shows every value as 0").arg(channel.name));
		}
		if (!stream.enable.isEmpty()) {
			const RegDef *enable = map.registerNamed(stream.enable);
			if (!enable) streamError(QObject::tr("enable names no register: %1").arg(stream.enable));
			else if (!enable->rw || !enable->isNumeric())
				streamError(QObject::tr("enable names %1, which a host cannot write as a number").arg(stream.enable));
		}
		if (!stream.rateReg.isEmpty()) {
			const RegDef *rate = map.registerNamed(stream.rateReg);
			if (!rate) streamError(QObject::tr("rate_reg names no register: %1").arg(stream.rateReg));
			else if (!rate->isNumeric() || !rate->readable)
				streamError(QObject::tr("rate_reg names %1, which is not a number that can be read").arg(stream.rateReg));
		}
		/* no register over a window: a tool that polled it would read the window at every poll */
		for (const RegDef &def : map.regs)
			if (int(def.addr) < end && int(def.addr) + def.size > first)
				streamError(QObject::tr("its window shares bytes with the register %1 (%2)").arg(def.name, addrText(def.addr)));
		for (int o = 0; o < s; o++) {
			const StreamDef &other = map.streams[o];
			if (int(other.addr) < end && int(other.addr) + other.size > first)
				streamError(QObject::tr("its window shares bytes with the stream %1").arg(other.name));
		}
	}
	return issues;
}
