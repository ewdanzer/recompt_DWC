class_name GrowthText
extends RefCounted
## How the growth numbers read on screen (the sheet, the training panel, the guide and the farm's notices), in the
## player's language: category names, signed amounts with a true minus sign, ranges and requirement lines.

const STAT_KEYS := {"hp": "HP", "tp": "TP", "attack": "ATTACK", "defense": "DEFENSE", "wisdom": "WISDOM",
		"speed": "SPEED"}
const EFFECT_KEYS := {"satiety": "SATIETY", "hp": "HP", "battles": "BATTLES", "stress": "STRESS",
		"bond": "BOND", "fatigue": "FATIGUE"}
const AFFINITIES := ["virus", "vaccine", "data", "dragon", "beast", "aquatic", "bird", "machine", "holy",
		"insect_plant", "dark"]
const AP := ["heat", "cold", "thunder", "light", "darkness"]


## "BOTAMON" -> "Botamon"; an ID without a name stays as it is.
static func display_name(raw: String) -> String:
	return raw.substr(0, 1).to_upper() + raw.substr(1).to_lower()


## A category of the game ("holy", "heat", "attack") in the player's language.
static func category(id: String) -> String:
	if STAT_KEYS.has(id):
		return TranslationServer.translate(STAT_KEYS[id])
	return TranslationServer.translate("CAT_" + id.to_upper())


static func effect(kind: String) -> String:
	return TranslationServer.translate(EFFECT_KEYS.get(kind, kind))


## "+5", "−4" (U+2212), "0".
static func signed(n: int) -> String:
	if n > 0:
		return "+%d" % n
	if n < 0:
		return "−%d" % -n
	return "0"


## "Defesa +5", or "Defesa +3 a +8" when the ends differ.
static func amount_range(label: String, low: int, high: int) -> String:
	if low == high:
		return "%s %s" % [label, signed(low)]
	return "%s %s" % [label, TranslationServer.translate("RANGE_TO") % [signed(low), signed(high)]]


## What a cage is (a row of FarmCore.cages()), a line for each thing it has.
static func cage(c: Dictionary) -> String:
	var lines := PackedStringArray([TranslationServer.translate("CAGE_SPACE") % [int(c["cells"]), int(c["capacity"])]])
	var names := func(ids: Array) -> String: return ", ".join(ids.map(func(id: String) -> String: return category(id)))
	if not c["likes"].is_empty():
		lines.append(TranslationServer.translate("CAGE_LIKES") % names.call(c["likes"]))
	if not c["trains"].is_empty():
		lines.append(TranslationServer.translate("CAGE_TRAINS") % names.call(c["trains"]))
	for t: Dictionary in c["timed"]:
		lines.append(TranslationServer.translate("CAGE_TIMED") % [effect(t["kind"]), signed(int(t["amount"])),
				2 * int(t["every"])])  # a tick is 2 minutes
	if c["keeper"]:
		lines.append(TranslationServer.translate("CAGE_KEEPER"))
	return "\n".join(lines)


## What troubles a Digimon in its cage (the snapshot's "cage"), the worst first, as translation keys: "CAGE_<key>" is
## the word and "CAGE_<key>_WHY" the explanation.
static func cage_troubles(at: Dictionary) -> PackedStringArray:
	var out := PackedStringArray()
	if int(at.get("sick_mates", 0)) > 0:
		out.append("CAGE_SICK_MATE")
	for kind in ["crowded", "cramped", "alone"]:
		if at.get(kind, false):
			out.append("CAGE_" + kind.to_upper())
	return out


## A requirement's name: the category for affinity and stat lines, else the kind's own.
static func requirement(line: Dictionary) -> String:
	var kind := String(line.get("kind", ""))
	if kind == "affinity" or kind == "stat":
		return category(String(line.get("what", "")))
	return TranslationServer.translate("REQ_" + kind.to_upper())


## "Sagrado: 7 / ??", "Sagrado: 20 / 20 ✓".
static func requirement_line(line: Dictionary) -> String:
	var value: Variant = line.get("value")
	var wanted: String = TranslationServer.translate("UNKNOWN_VALUE") if value == null else str(int(value))
	var text := "%s: %d / %s" % [requirement(line), int(line.get("current", 0)), wanted]
	return text + " ✓" if line.get("met", false) else text
