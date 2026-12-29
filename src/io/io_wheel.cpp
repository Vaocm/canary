/**
 * Canary - A free and open-source MMORPG server emulator
 * Copyright (©) 2019–present OpenTibiaBR <opentibiabr@outlook.com>
 * Repository: https://github.com/opentibiabr/canary
 * License: https://github.com/opentibiabr/canary/blob/main/LICENSE
 * Contributors: https://github.com/opentibiabr/canary/graphs/contributors
 * Website: https://docs.opentibiabr.com/
 */

#include "io/io_wheel.hpp"

#include "enums/player_wheel.hpp"
#include "kv/kv.hpp"
#include "creatures/players/player.hpp"
#include "creatures/players/components/wheel/wheel_definitions.hpp"
#include "creatures/combat/spells.hpp"
#include "creatures/players/vocations/vocation.hpp"
#include "utils/tools.hpp"

#define MITIGATION_INCREASE 0.075
#define MANA_LEECH_INCREASE 0.25
#define HEALTH_LEECH_INCREASE 0.75
#define REVELATION_MASTERY_INCREASE 125 // promotion points

/**
 * @brief This namespace groups together variables, functions, and class definitions within a specific scope.
 * @brief Utilizing namespaces in C++ is a strategic approach to mitigate the need for file inclusions in header files (.hpp).
 * @details This practice helps to prevent a variety of issues and reduces compilation complexity. Moreover, it aids in keeping the executable size minimal.
 * @details Using this namespace helps prevent naming conflicts between different sections of the code.
 * @details It enhances code organization and readability, and provides a clear context for the elements defined within it.
 */
namespace InternalPlayerWheel {
	// Spells vector
	std::vector<std::string> m_focusSpells {
		"Eternal Winter",
		"Hell's Core",
		"Rage of the Skies",
		"Wrath of Nature"
	};

	// Soul Eater (Vocation Adjustments 2026): the Sorcerer "special spells" augment (replaces Augmented Sap Strength).
	std::vector<std::string> m_specialSpells {
		"Lightning",
		"Strong Energy Strike",
		"Strong Flame Strike"
	};

	/**
	 * @brief Registers spell data in the Wheel of Destiny for a given spell name and grade type.
	 *
	 * This function registers the specified spell's data in the Wheel of Destiny, applying various boosts and upgrades
	 * based on the provided spell data and grade type. It supports instant spells and a special "Any_Focus_Mage_Spell"
	 * case which registers multiple focus spells.
	 *
	 * @tparam T The type of spell data.
	 * @param spellData The spell data to register.
	 * @param name The name of the spell to register.
	 * @param gradeType The grade type of the spell.
	 */
	template <typename T>
	void registerWheelSpellTable(const T &spellData, const std::string &name, WheelSpellGrade_t gradeType) {
		if (name == "Any_Focus_Mage_Spell") {
			for (const std::string &focusSpellName : m_focusSpells) {
				g_logger().trace("[{}] registered any spell: {}", __FUNCTION__, focusSpellName);
				registerWheelSpellTable(spellData, focusSpellName, gradeType);
			}
			return;
		}
		if (name == "Any_Special_Mage_Spell") {
			for (const std::string &specialSpellName : m_specialSpells) {
				registerWheelSpellTable(spellData, specialSpellName, gradeType);
			}
			return;
		}

		const auto &spell = g_spells().getInstantSpellByName(name);
		if (spell) {
			g_logger().trace("[{}] registering instant spell with name {}", __FUNCTION__, spell->getName());
			// Increase data (damage, healing and critical damage are kept in hundredths of a percent)
			const auto increaseData = spellData.increase;
			if (increaseData.damage > 0) {
				spell->setWheelOfDestinyBoost(WheelSpellBoost_t::DAMAGE, gradeType, static_cast<int32_t>(std::lround(increaseData.damage * 100)));
			}
			if (increaseData.heal > 0) {
				spell->setWheelOfDestinyBoost(WheelSpellBoost_t::HEAL, gradeType, static_cast<int32_t>(std::lround(increaseData.heal * 100)));
			}
			if (increaseData.criticalDamage > 0) {
				spell->setWheelOfDestinyBoost(WheelSpellBoost_t::CRITICAL_DAMAGE, gradeType, static_cast<int32_t>(std::lround(increaseData.criticalDamage * 100)));
			}
			if (increaseData.criticalChance > 0) {
				// Soul Eater: the table is in % but the combat crit roll uses hundredths of a percent (10000 = 100%)
				spell->setWheelOfDestinyBoost(WheelSpellBoost_t::CRITICAL_CHANCE, gradeType, increaseData.criticalChance * 100);
			}

			// Decrease data
			const auto decreaseData = spellData.decrease;
			if (decreaseData.cooldown > 0) {
				spell->setWheelOfDestinyBoost(WheelSpellBoost_t::COOLDOWN, gradeType, decreaseData.cooldown * 1000);
			}
			if (decreaseData.manaCost > 0) {
				spell->setWheelOfDestinyBoost(WheelSpellBoost_t::MANA, gradeType, decreaseData.manaCost);
			}
			if (decreaseData.secondaryGroupCooldown > 0) {
				spell->setWheelOfDestinyBoost(WheelSpellBoost_t::SECONDARY_GROUP_COOLDOWN, gradeType, decreaseData.secondaryGroupCooldown * 1000);
			}
			// Leech data
			const auto leechData = spellData.leech;
			if (leechData.mana > 0) {
				spell->setWheelOfDestinyBoost(WheelSpellBoost_t::MANA_LEECH, gradeType, leechData.mana * 100);
			}
			if (leechData.life > 0) {
				spell->setWheelOfDestinyBoost(WheelSpellBoost_t::LIFE_LEECH, gradeType, leechData.life * 100);
			}
			spell->setWheelOfDestinyUpgraded(true);
		} else {
			g_logger().warn("[{}] Spell with name {} could not be found and was ignored", __FUNCTION__, name);
		}
	}

	/**
	 * @brief Helper function to bind member functions with placeholders.
	 *
	 * This function takes an object and a member function and returns a callable object
	 * that binds the member function to the object, allowing placeholders for additional arguments.
	 *
	 * @tparam Object Type of the object to bind.
	 * @tparam Function Type of the member function to bind.
	 * @param object The object to bind the member function to.
	 * @param function The member function to bind.
	 * @return A callable object that represents the bound member function.
	 */
	template <typename Object, typename Function>
	auto bindMapFunction(Object object, Function function) {
		return std::bind(function, object, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3, std::placeholders::_4);
	}

} // End namespace

bool IOWheel::initializeGlobalData(bool reload /* = false*/) {
	// Initialize map data from each vocation for wheel
	initializeMapData();

	// Register spells for druid
	for (const auto &data : getWheelBonusData().spells.druid) {
		for (size_t i = 1; i < 3; ++i) {
			const auto &grade = data.grade[i];
			InternalPlayerWheel::registerWheelSpellTable(grade, data.name, static_cast<WheelSpellGrade_t>(i));
		}
	}

	// Register spells for knight
	for (const auto &data : getWheelBonusData().spells.knight) {
		for (size_t i = 1; i < 3; ++i) {
			const auto &grade = data.grade[i];
			InternalPlayerWheel::registerWheelSpellTable(grade, data.name, static_cast<WheelSpellGrade_t>(i));
		}
	}

	// Register spells for paladin
	for (const auto &data : getWheelBonusData().spells.paladin) {
		for (size_t i = 1; i < 3; ++i) {
			const auto &grade = data.grade[i];
			InternalPlayerWheel::registerWheelSpellTable(grade, data.name, static_cast<WheelSpellGrade_t>(i));
		}
	}

	// Register spells for the Soul Eater Assassin
	for (const auto &data : getWheelBonusData().spells.assassin) {
		for (size_t i = 1; i < 3; ++i) {
			const auto &grade = data.grade[i];
			InternalPlayerWheel::registerWheelSpellTable(grade, data.name, static_cast<WheelSpellGrade_t>(i));
		}
	}

	// Register spells for sorcerer
	for (const auto &data : getWheelBonusData().spells.sorcerer) {
		for (size_t i = 1; i < 3; ++i) {
			const auto &grade = data.grade[i];
			InternalPlayerWheel::registerWheelSpellTable(grade, data.name, static_cast<WheelSpellGrade_t>(i));
		}
	}

	// Register spells specific to the Monk vocation from the wheel bonus data
	for (const auto &data : getWheelBonusData().spells.monk) {
		// Loop through each spell grade (1 and 2)
		for (size_t i = 1; i < 3; ++i) {
			const auto &grade = data.grade[i];

			// Register the spell name and its corresponding grade in the internal spell table
			InternalPlayerWheel::registerWheelSpellTable(grade, data.name, static_cast<WheelSpellGrade_t>(i));
		}
	}

	// Register enum with default values for each vocation
	if (!reload) {
		g_logger().debug("Loading wheel of destiny... [Success]");
	} else {
		g_logger().debug("Reloading wheel of destiny... [Success]");
	}
	return true;
}

const IOWheelBonusData::DataArray &IOWheel::getWheelBonusData() const {
	return m_wheelBonusData;
}

const std::vector<std::string> &IOWheel::getFocusSpells() const {
	return InternalPlayerWheel::m_focusSpells;
}

using VocationBonusFunction = std::function<void(const std::shared_ptr<Player> &, uint16_t, uint8_t, PlayerWheelMethodsBonusData &)>;
using VocationBonusMap = std::map<WheelSlots_t, VocationBonusFunction>;
const VocationBonusMap &IOWheel::getWheelMapFunctions() const {
	return m_vocationBonusMap;
}

std::pair<int, int> IOWheel::getRevelationStatByStage(WheelStageEnum_t stageType) const {
	// Let's remove one, because the std::array starts with 0 and the stages with 1
	const auto &array = m_wheelBonusData.revelation.stats[static_cast<uint8_t>(stageType) - 1];
	return std::make_pair(array.damage, array.healing);
}

int8_t IOWheel::getSlotPrioritaryOrder(WheelSlots_t slot) const {
	if (slot == WheelSlots_t::SLOT_BLUE_50 || slot == WheelSlots_t::SLOT_RED_50 || slot == WheelSlots_t::SLOT_PURPLE_50 || slot == WheelSlots_t::SLOT_GREEN_50) {
		return 0;
	}

	if (slot == WheelSlots_t::SLOT_GREEN_TOP_75 || slot == WheelSlots_t::SLOT_GREEN_BOTTOM_75 || slot == WheelSlots_t::SLOT_RED_TOP_75 || slot == WheelSlots_t::SLOT_RED_BOTTOM_75 || slot == WheelSlots_t::SLOT_PURPLE_TOP_75 || slot == WheelSlots_t::SLOT_PURPLE_BOTTOM_75 || slot == WheelSlots_t::SLOT_BLUE_TOP_75 || slot == WheelSlots_t::SLOT_BLUE_BOTTOM_75) {
		return 1;
	}

	if (slot == WheelSlots_t::SLOT_GREEN_BOTTOM_100 || slot == WheelSlots_t::SLOT_GREEN_MIDDLE_100 || slot == WheelSlots_t::SLOT_GREEN_TOP_100 || slot == WheelSlots_t::SLOT_RED_BOTTOM_100 || slot == WheelSlots_t::SLOT_RED_MIDDLE_100 || slot == WheelSlots_t::SLOT_RED_TOP_100 || slot == WheelSlots_t::SLOT_PURPLE_BOTTOM_100 || slot == WheelSlots_t::SLOT_PURPLE_MIDDLE_100 || slot == WheelSlots_t::SLOT_PURPLE_TOP_100 || slot == WheelSlots_t::SLOT_BLUE_BOTTOM_100 || slot == WheelSlots_t::SLOT_BLUE_MIDDLE_100 || slot == WheelSlots_t::SLOT_BLUE_TOP_100) {
		return 2;
	}

	if (slot == WheelSlots_t::SLOT_GREEN_TOP_150 || slot == WheelSlots_t::SLOT_GREEN_BOTTOM_150 || slot == WheelSlots_t::SLOT_RED_TOP_150 || slot == WheelSlots_t::SLOT_RED_BOTTOM_150 || slot == WheelSlots_t::SLOT_PURPLE_TOP_150 || slot == WheelSlots_t::SLOT_PURPLE_BOTTOM_150 || slot == WheelSlots_t::SLOT_BLUE_TOP_150 || slot == WheelSlots_t::SLOT_BLUE_BOTTOM_150) {
		return 3;
	}

	if (slot == WheelSlots_t::SLOT_GREEN_200 || slot == WheelSlots_t::SLOT_RED_200 || slot == WheelSlots_t::SLOT_PURPLE_200 || slot == WheelSlots_t::SLOT_BLUE_200) {
		return 4;
	}

	g_logger().error("[{}] unknown wheel slot type': {}", __FUNCTION__, slot);
	return -1;
}

void IOWheel::initializeMapData() {
	initializeWheelMapFunctions();

	initializeDruidSpells();
	initializeKnightSpells();
	initializePaladinSpells();
	initializeAssassinSpells();
	initializeSorcererSpells();
	initializeMonkSpells();
}

void IOWheel::initializeDruidSpells() {
	m_wheelBonusData.spells.druid[0].name = "Strong Ice Wave";
	m_wheelBonusData.spells.druid[0].grade[1].increase.damage = 6;
	m_wheelBonusData.spells.druid[0].grade[2].increase.area = true; // Soul Eater (Vocation Adjustments 2026): II enlarged area (strong_ice_wave.lua)

	m_wheelBonusData.spells.druid[1].name = "Mass Healing";
	m_wheelBonusData.spells.druid[1].grade[1].increase.heal = 4;
	m_wheelBonusData.spells.druid[1].grade[2].increase.area = true;

	m_wheelBonusData.spells.druid[2].name = "Heal Friend"; // Soul Eater (Wheel of December 2026): was Nature's Embrace
	m_wheelBonusData.spells.druid[2].grade[1].increase.heal = 4;
	m_wheelBonusData.spells.druid[2].grade[2].increase.heal = 6;

	m_wheelBonusData.spells.druid[3].name = "Terra Wave";
	m_wheelBonusData.spells.druid[3].grade[1].increase.damage = 6.5;
	m_wheelBonusData.spells.druid[3].grade[2].leech.life = 10;

	// Soul Eater: druid wheel like real Tibia. Strong Ice Wave moved to the red 50 / blue 200 slots;
	// red 200 / blue 50 are Augmented Forked Spells (I: -2s cooldown, II: jumps to +1 additional target) for both Forked spells.
	m_wheelBonusData.spells.druid[4].name = "Forked Thorns";
	m_wheelBonusData.spells.druid[4].grade[1].decrease.cooldown = 2;
	m_wheelBonusData.spells.druid[4].grade[2].increase.additionalTarget = 1;

	m_wheelBonusData.spells.druid[5].name = "Forked Glacier";
	m_wheelBonusData.spells.druid[5].grade[1].decrease.cooldown = 2;
	m_wheelBonusData.spells.druid[5].grade[2].increase.additionalTarget = 1;
}

void IOWheel::initializeKnightSpells() {
	m_wheelBonusData.spells.knight[0].name = "Front Sweep";
	m_wheelBonusData.spells.knight[0].grade[1].increase.damage = 40;
	m_wheelBonusData.spells.knight[0].grade[2].increase.area = true; // Soul Eater (Vocation Adjustments 2026): II enlarged shape (front_sweep.lua)

	m_wheelBonusData.spells.knight[1].name = "Groundshaker";
	m_wheelBonusData.spells.knight[1].grade[1].decrease.cooldown = 2;
	m_wheelBonusData.spells.knight[1].grade[2].increase.damage = 12.5;

	// Soul Eater (Vocation Adjustments 2026): Augmented Shield Slam replaces Augmented Chivalrous Challenge.
	// I: +15% life leech. II: 25% less damage from the next hostile auto attack (shield_slam.lua).
	m_wheelBonusData.spells.knight[2].name = "Shield Slam";
	m_wheelBonusData.spells.knight[2].grade[1].leech.life = 15;
	m_wheelBonusData.spells.knight[2].grade[2].increase.damageReduction = 25;

	m_wheelBonusData.spells.knight[3].name = "Intense Wound Cleansing";
	m_wheelBonusData.spells.knight[3].grade[1].increase.heal = 125;
	m_wheelBonusData.spells.knight[3].grade[2].decrease.cooldown = 60;

	m_wheelBonusData.spells.knight[4].name = "Fierce Berserk";
	m_wheelBonusData.spells.knight[4].grade[1].decrease.manaCost = 30;
	m_wheelBonusData.spells.knight[4].grade[2].increase.damage = 10;
}

void IOWheel::initializePaladinSpells() {
	// Soul Eater (Vocation Adjustments 2026): Augmented Ethereal Barrage replaces Augmented Sharpshooter. I: +10% life leech, II: +10% critical hit chance.
	m_wheelBonusData.spells.paladin[0].name = "Ethereal Barrage";
	m_wheelBonusData.spells.paladin[0].grade[1].leech.life = 10;
	m_wheelBonusData.spells.paladin[0].grade[2].increase.criticalChance = 10;

	m_wheelBonusData.spells.paladin[1].name = "Strong Ethereal Spear";
	m_wheelBonusData.spells.paladin[1].grade[1].decrease.cooldown = 2;
	m_wheelBonusData.spells.paladin[1].grade[2].increase.damage = 380;

	m_wheelBonusData.spells.paladin[2].name = "Divine Dazzle";
	m_wheelBonusData.spells.paladin[2].grade[1].increase.additionalTarget = 2;
	m_wheelBonusData.spells.paladin[2].grade[2].increase.additionalTarget = 2; // the target count is read per grade
	m_wheelBonusData.spells.paladin[2].grade[2].increase.duration = 4;
	m_wheelBonusData.spells.paladin[2].grade[2].decrease.cooldown = 8;

	// Soul Eater (Vocation Adjustments 2026): Augmented Divine Barrage replaces Augmented Swift Foot. I: +8% base damage, II: +12% more.
	m_wheelBonusData.spells.paladin[3].name = "Divine Barrage";
	m_wheelBonusData.spells.paladin[3].grade[1].increase.damage = 8;
	m_wheelBonusData.spells.paladin[3].grade[2].increase.damage = 12;

	m_wheelBonusData.spells.paladin[4].name = "Divine Caldera";
	m_wheelBonusData.spells.paladin[4].grade[1].decrease.manaCost = 20;
	m_wheelBonusData.spells.paladin[4].grade[2].increase.damage = 10;
}

void IOWheel::initializeSorcererSpells() {
	// Soul Eater (Vocation Adjustments 2026): Augmented Magic Shield -> Augmented Death Echo.
	// I: -2s cooldown, II: +12% base damage.
	m_wheelBonusData.spells.sorcerer[0].name = "Death Echo";
	m_wheelBonusData.spells.sorcerer[0].grade[1].decrease.cooldown = 2;
	m_wheelBonusData.spells.sorcerer[0].grade[2].increase.damage = 12;

	// Soul Eater (Vocation Adjustments 2026): Augmented Sap Strength -> Augmented Special Spells
	// (Lightning, Strong Energy Strike, Strong Flame Strike). I: -4s cooldown, II: +50% base damage.
	m_wheelBonusData.spells.sorcerer[1].name = "Any_Special_Mage_Spell";
	m_wheelBonusData.spells.sorcerer[1].grade[1].decrease.cooldown = 4;
	m_wheelBonusData.spells.sorcerer[1].grade[2].increase.damage = 50;

	m_wheelBonusData.spells.sorcerer[2].name = "Energy Wave";
	m_wheelBonusData.spells.sorcerer[2].grade[1].increase.area = true;
	m_wheelBonusData.spells.sorcerer[2].grade[2].increase.area = true; // the area is read per grade, so grade II has to keep it
	m_wheelBonusData.spells.sorcerer[2].grade[2].increase.damage = 10;

	m_wheelBonusData.spells.sorcerer[3].name = "Great Fire Wave";
	m_wheelBonusData.spells.sorcerer[3].grade[1].increase.criticalDamage = 15;
	m_wheelBonusData.spells.sorcerer[3].grade[2].increase.damage = 5;

	m_wheelBonusData.spells.sorcerer[4].name = "Any_Focus_Mage_Spell";
	m_wheelBonusData.spells.sorcerer[4].grade[1].increase.damage = 5;
	m_wheelBonusData.spells.sorcerer[4].grade[2].decrease.cooldown = 4;
	m_wheelBonusData.spells.sorcerer[4].grade[2].decrease.secondaryGroupCooldown = 4;
}

void IOWheel::initializeMonkSpells() {
	// Mass Spirit Mend: Grade 1 increases healing; Grade 2 reduces cooldown
	m_wheelBonusData.spells.monk[0].name = "Mass Spirit Mend";
	m_wheelBonusData.spells.monk[0].grade[1].increase.heal = 8;
	m_wheelBonusData.spells.monk[0].grade[2].decrease.cooldown = 4;

	// Mystic Repulse: Grade 1 reduces cooldown; Grade 2 increases damage
	m_wheelBonusData.spells.monk[1].name = "Mystic Repulse";
	m_wheelBonusData.spells.monk[1].grade[1].decrease.cooldown = 4;
	m_wheelBonusData.spells.monk[1].grade[2].increase.damage = 60;

	// Chained Penance: Grade 1 adds 1 extra target; Grade 2 adds 18% damage
	// (the target count is read per grade, so grade 2 has to keep the +1)
	m_wheelBonusData.spells.monk[2].name = "Chained Penance";
	m_wheelBonusData.spells.monk[2].grade[1].increase.additionalTarget = 1;
	m_wheelBonusData.spells.monk[2].grade[2].increase.additionalTarget = 1;
	m_wheelBonusData.spells.monk[2].grade[2].increase.damage = 18;

	// Flurry of Blows: Grade 1 enlarges the area (flurry_of_blows.lua, kept at grade 2); Grade 2 increases damage
	m_wheelBonusData.spells.monk[3].name = "Flurry of Blows";
	m_wheelBonusData.spells.monk[3].grade[1].increase.area = true;
	m_wheelBonusData.spells.monk[3].grade[2].increase.area = true;
	m_wheelBonusData.spells.monk[3].grade[2].increase.damage = 15;

	// Soul Eater (Vocation Adjustments 2026): Augmented Thousand Fist Blows replaces Augmented Sweeping Takedown.
	// Grade 1: +40% critical extra damage; Grade 2: -4s cooldown
	m_wheelBonusData.spells.monk[4].name = "Thousand Fist Blows";
	m_wheelBonusData.spells.monk[4].grade[1].increase.criticalDamage = 40;
	m_wheelBonusData.spells.monk[4].grade[2].decrease.cooldown = 4;
}

// Soul Eater: the Assassin shares the Paladin wheel layout, but its five augmented-spell slices unlock Assassin spells.
// Blood Rush: -30 mana / -6s cooldown. Knife Bloom: -3s cooldown / +12% damage. Chain Shuriken: -1s cooldown / +12% damage.
// Caltrops: -5s cooldown / -40 mana. Kunai Fan: -30 mana / +10% damage.
void IOWheel::initializeAssassinSpells() {
	m_wheelBonusData.spells.assassin[0].name = "Blood Rush";
	m_wheelBonusData.spells.assassin[0].grade[1].decrease.manaCost = 30;
	m_wheelBonusData.spells.assassin[0].grade[2].decrease.cooldown = 6;

	m_wheelBonusData.spells.assassin[1].name = "Knife Bloom";
	m_wheelBonusData.spells.assassin[1].grade[1].decrease.cooldown = 3;
	m_wheelBonusData.spells.assassin[1].grade[2].increase.damage = 12;

	m_wheelBonusData.spells.assassin[2].name = "Chain Shuriken";
	m_wheelBonusData.spells.assassin[2].grade[1].decrease.cooldown = 1;
	m_wheelBonusData.spells.assassin[2].grade[2].increase.damage = 12;

	m_wheelBonusData.spells.assassin[3].name = "Caltrops";
	m_wheelBonusData.spells.assassin[3].grade[1].decrease.cooldown = 5;
	m_wheelBonusData.spells.assassin[3].grade[2].decrease.manaCost = 40;

	m_wheelBonusData.spells.assassin[4].name = "Kunai Fan";
	m_wheelBonusData.spells.assassin[4].grade[1].decrease.manaCost = 30;
	m_wheelBonusData.spells.assassin[4].grade[2].increase.damage = 10;
}

bool IOWheel::isMaxPointAddedToSlot(const std::shared_ptr<Player> &player, uint16_t points, WheelSlots_t slotType) const {
	return points == player->wheel().getPointsBySlotType(slotType) && points == player->wheel().getMaxPointsPerSlot(slotType);
}

bool IOWheel::isKnight(uint8_t vocationId) const {
	return vocationId == Vocation_t::VOCATION_KNIGHT_CIP;
}

bool IOWheel::isPaladin(uint8_t vocationId) const {
	return vocationId == Vocation_t::VOCATION_PALADIN_CIP;
}

bool IOWheel::isSorcerer(uint8_t vocationId) const {
	return vocationId == Vocation_t::VOCATION_SORCERER_CIP;
}

bool IOWheel::isDruid(uint8_t vocationId) const {
	return vocationId == Vocation_t::VOCATION_DRUID_CIP;
}

bool IOWheel::isMonk(uint8_t vocationId) const {
	return vocationId == Vocation_t::VOCATION_MONK_CIP;
}

void IOWheel::addSpell(const std::shared_ptr<Player> &player, PlayerWheelMethodsBonusData &bonusData, WheelSlots_t slotType, uint16_t points, const std::string &spellName) const {
	if (isMaxPointAddedToSlot(player, points, slotType)) {
		// Soul Eater: the Assassin (vocation 11) and the Shadow Ninja (12) use the Paladin slices, but unlock their own spells
		if (const auto &vocation = player->getVocation(); vocation && (vocation->getId() == 11 || vocation->getId() == 12)) {
			static const std::unordered_map<std::string, std::string> assassinSpells = {
				{ "Sharpshooter", "Blood Rush" },
				{ "Ethereal Barrage", "Blood Rush" }, // Soul Eater: the Paladin slice is now Ethereal Barrage
				{ "Strong Ethereal Spear", "Knife Bloom" },
				{ "Divine Dazzle", "Chain Shuriken" },
				{ "Swift Foot", "Caltrops" },
				{ "Divine Barrage", "Caltrops" }, // Soul Eater: the Paladin slice is now Divine Barrage
				{ "Divine Caldera", "Kunai Fan" },
			};
			if (const auto it = assassinSpells.find(spellName); it != assassinSpells.end()) {
				bonusData.spells.push_back(it->second);
				return;
			}
		}
		bonusData.spells.push_back(spellName);
	}
}

void IOWheel::addGemVessel(const std::shared_ptr<Player> &player, PlayerWheelMethodsBonusData &bonusData, WheelSlots_t slotType, uint16_t points) const {
	if (isMaxPointAddedToSlot(player, points, slotType)) {
		bonusData.gemVessels++;
		bonusData.stats.damage += 1;
		bonusData.stats.healing += 1;
	}
}

void IOWheel::addRevelationMastery(const std::shared_ptr<Player> &player, PlayerWheelMethodsBonusData &bonusData, WheelSlots_t slotType, WheelGemAffinity_t affinity, uint16_t points) const {
	if (isMaxPointAddedToSlot(player, points, slotType)) {
		bonusData.revelationMastery[static_cast<uint8_t>(affinity)] += REVELATION_MASTERY_INCREASE;
	}
}

void IOWheel::initializeWheelMapFunctions() {
	VocationBonusMap vocationBonusMap;
	vocationBonusMap = {
		{}, // Index 0 is empty, the wheel enum init at index 1 (WheelSlots_t::SLOT_GREEN_200)
		{ WheelSlots_t::SLOT_GREEN_200, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotGreen200) },
		{ WheelSlots_t::SLOT_GREEN_TOP_150, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotGreenTop150) },
		{ WheelSlots_t::SLOT_GREEN_TOP_100, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotGreenTop100) },
		{ WheelSlots_t::SLOT_RED_TOP_100, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotRedTop100) },
		{ WheelSlots_t::SLOT_RED_TOP_150, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotRedTop150) },
		{ WheelSlots_t::SLOT_RED_200, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotRed200) },
		{ WheelSlots_t::SLOT_GREEN_BOTTOM_150, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotGreenBottom150) },
		{ WheelSlots_t::SLOT_GREEN_MIDDLE_100, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotGreenMiddle100) },
		{ WheelSlots_t::SLOT_GREEN_TOP_75, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotGreenTop75) },
		{ WheelSlots_t::SLOT_RED_TOP_75, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotRedTop75) },
		{ WheelSlots_t::SLOT_RED_MIDDLE_100, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotRedMiddle100) },
		{ WheelSlots_t::SLOT_RED_BOTTOM_150, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotRedBottom150) },
		{ WheelSlots_t::SLOT_GREEN_BOTTOM_100, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotGreenBottom100) },
		{ WheelSlots_t::SLOT_GREEN_BOTTOM_75, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotGreenBottom75) },
		{ WheelSlots_t::SLOT_GREEN_50, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotGreen50) },
		{ WheelSlots_t::SLOT_RED_50, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotRed50) },
		{ WheelSlots_t::SLOT_RED_BOTTOM_75, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotRedBottom75) },
		{ WheelSlots_t::SLOT_RED_BOTTOM_100, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotRedBottom100) },
		{ WheelSlots_t::SLOT_BLUE_TOP_100, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotBlueTop100) },
		{ WheelSlots_t::SLOT_BLUE_TOP_75, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotBlueTop75) },
		{ WheelSlots_t::SLOT_BLUE_50, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotBlue50) },
		{ WheelSlots_t::SLOT_PURPLE_50, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotPurple50) },
		{ WheelSlots_t::SLOT_PURPLE_TOP_75, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotPurpleTop75) },
		{ WheelSlots_t::SLOT_PURPLE_TOP_100, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotPurpleTop100) },
		{ WheelSlots_t::SLOT_BLUE_TOP_150, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotBlueTop150) },
		{ WheelSlots_t::SLOT_BLUE_MIDDLE_100, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotBlueMiddle100) },
		{ WheelSlots_t::SLOT_BLUE_BOTTOM_75, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotBlueBottom75) },
		{ WheelSlots_t::SLOT_PURPLE_BOTTOM_75, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotPurpleBottom75) },
		{ WheelSlots_t::SLOT_PURPLE_MIDDLE_100, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotPurpleMiddle100) },
		{ WheelSlots_t::SLOT_PURPLE_TOP_150, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotPurpleTop150) },
		{ WheelSlots_t::SLOT_BLUE_200, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotBlue200) },
		{ WheelSlots_t::SLOT_BLUE_BOTTOM_150, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotBlueBottom150) },
		{ WheelSlots_t::SLOT_BLUE_BOTTOM_100, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotBlueBottom100) },
		{ WheelSlots_t::SLOT_PURPLE_BOTTOM_100, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotPurpleBottom100) },
		{ WheelSlots_t::SLOT_PURPLE_BOTTOM_150, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotPurpleBottom150) },
		{ WheelSlots_t::SLOT_PURPLE_200, InternalPlayerWheel::bindMapFunction(this, &IOWheel::slotPurple200) }
	};

	m_vocationBonusMap = vocationBonusMap;
}

// SLOT_GREEN_200 = 1
void IOWheel::slotGreen200(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	auto pointsInSlot = isMaxPointAddedToSlot(player, points, WheelSlots_t::SLOT_GREEN_200);
	if (isKnight(vocationCipId)) {
		bonusData.stats.health += 3 * points;
		bonusData.stats.mana += 1 * points;
		if (pointsInSlot) {
			bonusData.instant.battleInstinct = true;
		}
	} else if (isPaladin(vocationCipId)) {
		bonusData.stats.health += 2 * points;
		bonusData.stats.mana += 3 * points;
		if (pointsInSlot) {
			bonusData.instant.positionalTactics = true;
		}
	} else if (isSorcerer(vocationCipId) || isDruid(vocationCipId)) {
		bonusData.stats.health += 1 * points;
		bonusData.stats.mana += 6 * points;
		if (pointsInSlot && isSorcerer(vocationCipId)) {
			bonusData.instant.runicMastery = true;
		} else if (pointsInSlot && isDruid(vocationCipId)) {
			bonusData.instant.healingLink = true;
		}
	} else {
		bonusData.stats.health += 2 * points;
		bonusData.stats.mana += 2 * points;
		if (pointsInSlot) {
			bonusData.instant.guidingPresence = true;
		}
	}
}

// SLOT_GREEN_TOP_150 = 2
void IOWheel::slotGreenTop150(const std::shared_ptr<Player> &player, uint16_t points, uint8_t, PlayerWheelMethodsBonusData &bonusData) const {
	bonusData.mitigation += MITIGATION_INCREASE * points;
	if (isMaxPointAddedToSlot(player, points, WheelSlots_t::SLOT_GREEN_TOP_150)) {
		bonusData.leech.manaLeech += MANA_LEECH_INCREASE;
	}
}

// SLOT_GREEN_TOP_100 = 3
void IOWheel::slotGreenTop100(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId)) {
		bonusData.stats.health += 3 * points;
	} else if (isPaladin(vocationCipId) || isMonk(vocationCipId)) {
		bonusData.stats.health += 2 * points;
	} else {
		bonusData.stats.health += 1 * points;
	}
	if (isMaxPointAddedToSlot(player, points, WheelSlots_t::SLOT_GREEN_TOP_100)) {
		bonusData.leech.lifeLeech += HEALTH_LEECH_INCREASE;
	}
}

// SLOT_RED_TOP_100 = 4
void IOWheel::slotRedTop100(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	auto pointsInSlot = isMaxPointAddedToSlot(player, points, WheelSlots_t::SLOT_RED_TOP_100);
	if (isKnight(vocationCipId)) {
		bonusData.stats.mana += 1 * points;
		if (pointsInSlot) {
			bonusData.skills.melee += 1;
		}
	} else if (isPaladin(vocationCipId)) {
		bonusData.stats.mana += 3 * points;
		if (pointsInSlot) {
			bonusData.skills.distance += 1;
		}
	} else if (isSorcerer(vocationCipId) || isDruid(vocationCipId)) {
		bonusData.stats.mana += 6 * points;
		if (pointsInSlot) {
			bonusData.skills.magic += 1;
		}
	} else {
		bonusData.stats.mana += 2 * points;
		if (pointsInSlot) {
			bonusData.skills.fist += 1;
		}
	}
}

// SLOT_RED_TOP_150 = 5
void IOWheel::slotRedTop150(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId)) {
		bonusData.stats.health += 3 * points;
	} else if (isPaladin(vocationCipId) || isMonk(vocationCipId)) {
		bonusData.stats.health += 2 * points;
	} else {
		bonusData.stats.health += 1 * points;
	}
	addGemVessel(player, bonusData, WheelSlots_t::SLOT_RED_TOP_150, points);
}

// SLOT_RED_200 = 6
void IOWheel::slotRed200(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_RED_200, points, "Front Sweep");
		bonusData.stats.health += 3 * points;
		bonusData.stats.mana += 1 * points;
	} else if (isPaladin(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_RED_200, points, "Ethereal Barrage");
		bonusData.stats.health += 2 * points;
		bonusData.stats.mana += 3 * points;
	} else if (isSorcerer(vocationCipId) || isDruid(vocationCipId)) {
		if (isSorcerer(vocationCipId)) {
			for (const std::string &focusSpellName : getFocusSpells()) {
				addSpell(player, bonusData, WheelSlots_t::SLOT_RED_200, points, focusSpellName);
			}
		} else {
			addSpell(player, bonusData, WheelSlots_t::SLOT_RED_200, points, "Forked Thorns");
			addSpell(player, bonusData, WheelSlots_t::SLOT_RED_200, points, "Forked Glacier");
		}
		bonusData.stats.health += 1 * points;
		bonusData.stats.mana += 6 * points;
	} else {
		addSpell(player, bonusData, WheelSlots_t::SLOT_RED_200, points, "Chained Penance");
		bonusData.stats.health += 2 * points;
		bonusData.stats.mana += 2 * points;
	}
}

// SLOT_GREEN_BOTTOM_150 = 7
void IOWheel::slotGreenBottom150(const std::shared_ptr<Player> &player, uint16_t points, uint8_t, PlayerWheelMethodsBonusData &bonusData) const {
	bonusData.mitigation += MITIGATION_INCREASE * points;
	addGemVessel(player, bonusData, WheelSlots_t::SLOT_GREEN_BOTTOM_150, points);
}

// SLOT_GREEN_MIDDLE_100 = 8
void IOWheel::slotGreenMiddle100(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_GREEN_MIDDLE_100, points, "Shield Slam");
		bonusData.stats.health += 3 * points;
	} else if (isPaladin(vocationCipId) || isMonk(vocationCipId)) {
		if (isPaladin(vocationCipId)) {
			addSpell(player, bonusData, WheelSlots_t::SLOT_GREEN_MIDDLE_100, points, "Strong Ethereal Spear");
		} else {
			addSpell(player, bonusData, WheelSlots_t::SLOT_GREEN_MIDDLE_100, points, "Mass Spirit Mend");
		}
		bonusData.stats.health += 2 * points;
	} else {
		if (isSorcerer(vocationCipId)) {
			for (const std::string &specialSpellName : InternalPlayerWheel::m_specialSpells) {
				addSpell(player, bonusData, WheelSlots_t::SLOT_GREEN_MIDDLE_100, points, specialSpellName);
			}
		} else {
			addSpell(player, bonusData, WheelSlots_t::SLOT_GREEN_MIDDLE_100, points, "Mass Healing");
		}
		bonusData.stats.health += 1 * points;
	}
}

// SLOT_GREEN_TOP_75 = 9
void IOWheel::slotGreenTop75(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId)) {
		bonusData.stats.mana += 1 * points;
	} else if (isPaladin(vocationCipId)) {
		bonusData.stats.mana += 3 * points;
	} else if (isSorcerer(vocationCipId) || isDruid(vocationCipId)) {
		bonusData.stats.mana += 6 * points;
	} else {
		bonusData.stats.mana += 2 * points;
	}
	addRevelationMastery(player, bonusData, WheelSlots_t::SLOT_GREEN_TOP_75, WheelGemAffinity_t::Green, points);
}

// SLOT_RED_TOP_75 = 10
void IOWheel::slotRedTop75(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId) || isMonk(vocationCipId)) {
		bonusData.stats.capacity += 5 * points;
	} else if (isPaladin(vocationCipId)) {
		bonusData.stats.capacity += 4 * points;
	} else {
		bonusData.stats.capacity += 2 * points;
	}
	addGemVessel(player, bonusData, WheelSlots_t::SLOT_RED_TOP_75, points);
}

// SLOT_RED_MIDDLE_100 = 11
void IOWheel::slotRedMiddle100(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_RED_MIDDLE_100, points, "Groundshaker");
		bonusData.stats.mana += 1 * points;
	} else if (isPaladin(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_RED_MIDDLE_100, points, "Divine Dazzle");
		bonusData.stats.mana += 3 * points;
	} else if (isSorcerer(vocationCipId) || isDruid(vocationCipId)) {
		if (isSorcerer(vocationCipId)) {
			addSpell(player, bonusData, WheelSlots_t::SLOT_RED_MIDDLE_100, points, "Death Echo");
		} else {
			addSpell(player, bonusData, WheelSlots_t::SLOT_RED_MIDDLE_100, points, "Heal Friend");
		}
		bonusData.stats.mana += 6 * points;
	} else {
		addSpell(player, bonusData, WheelSlots_t::SLOT_RED_MIDDLE_100, points, "Mystic Repulse");
		bonusData.stats.mana += 2 * points;
	}
}

// SLOT_RED_BOTTOM_150 = 12
void IOWheel::slotRedBottom150(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId)) {
		bonusData.stats.health += 3 * points;
	} else if (isPaladin(vocationCipId) || isMonk(vocationCipId)) {
		bonusData.stats.health += 2 * points;
	} else {
		bonusData.stats.health += 1 * points;
	}
	if (isMaxPointAddedToSlot(player, points, WheelSlots_t::SLOT_RED_BOTTOM_150)) {
		bonusData.leech.manaLeech += MANA_LEECH_INCREASE;
	}
}

// SLOT_GREEN_BOTTOM_100 = 13
void IOWheel::slotGreenBottom100(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_GREEN_BOTTOM_100, points, "Intense Wound Cleansing");
		bonusData.stats.health += 3 * points;
	} else if (isPaladin(vocationCipId) || isMonk(vocationCipId)) {
		if (isPaladin(vocationCipId)) {
			addSpell(player, bonusData, WheelSlots_t::SLOT_GREEN_BOTTOM_100, points, "Divine Barrage");
		} else {
			addSpell(player, bonusData, WheelSlots_t::SLOT_GREEN_BOTTOM_100, points, "Flurry of Blows");
		}
		bonusData.stats.health += 2 * points;
	} else {
		if (isSorcerer(vocationCipId)) {
			addSpell(player, bonusData, WheelSlots_t::SLOT_GREEN_BOTTOM_100, points, "Energy Wave");
		} else {
			addSpell(player, bonusData, WheelSlots_t::SLOT_GREEN_BOTTOM_100, points, "Terra Wave");
		}
		bonusData.stats.health += 1 * points;
	}
}

// SLOT_GREEN_BOTTOM_75 = 14
void IOWheel::slotGreenBottom75(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	auto pointsInSlot = isMaxPointAddedToSlot(player, points, WheelSlots_t::SLOT_GREEN_BOTTOM_75);
	if (isKnight(vocationCipId)) {
		bonusData.stats.mana += 1 * points;
		if (pointsInSlot) {
			bonusData.skills.melee += 1;
		}
	} else if (isPaladin(vocationCipId)) {
		bonusData.stats.mana += 3 * points;
		if (pointsInSlot) {
			bonusData.skills.distance += 1;
		}
	} else if (isSorcerer(vocationCipId) || isDruid(vocationCipId)) {
		bonusData.stats.mana += 6 * points;
		if (pointsInSlot) {
			bonusData.skills.magic += 1;
		}
	} else {
		bonusData.stats.mana += 2 * points;
		if (pointsInSlot) {
			bonusData.skills.fist += 1;
		}
	}
}

// SLOT_GREEN_50 = 15
void IOWheel::slotGreen50(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId) || isMonk(vocationCipId)) {
		bonusData.stats.capacity += 5 * points;
	} else if (isPaladin(vocationCipId)) {
		bonusData.stats.capacity += 4 * points;
	} else {
		bonusData.stats.capacity += 2 * points;
	}
	addGemVessel(player, bonusData, WheelSlots_t::SLOT_GREEN_50, points);
}

// SLOT_RED_50 = 16
void IOWheel::slotRed50(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	bonusData.mitigation += MITIGATION_INCREASE * points;
	if (isKnight(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_RED_50, points, "Fierce Berserk");
	} else if (isPaladin(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_RED_50, points, "Divine Caldera");
	} else if (isSorcerer(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_RED_50, points, "Great Fire Wave");
	} else if (isDruid(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_RED_50, points, "Strong Ice Wave");
	} else {
		addSpell(player, bonusData, WheelSlots_t::SLOT_RED_50, points, "Thousand Fist Blows");
	}
}

// SLOT_RED_BOTTOM_75 = 17
void IOWheel::slotRedBottom75(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId) || isMonk(vocationCipId)) {
		bonusData.stats.capacity += 5 * points;
	} else if (isPaladin(vocationCipId)) {
		bonusData.stats.capacity += 4 * points;
	} else {
		bonusData.stats.capacity += 2 * points;
	}
	addRevelationMastery(player, bonusData, WheelSlots_t::SLOT_RED_BOTTOM_75, WheelGemAffinity_t::Red, points);
}

// SLOT_RED_BOTTOM_100 = 18
void IOWheel::slotRedBottom100(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId)) {
		bonusData.stats.mana += 1 * points;
	} else if (isPaladin(vocationCipId)) {
		bonusData.stats.mana += 3 * points;
	} else if (isSorcerer(vocationCipId) || isDruid(vocationCipId)) {
		bonusData.stats.mana += 6 * points;
	} else {
		bonusData.stats.mana += 2 * points;
	}
	if (isMaxPointAddedToSlot(player, points, WheelSlots_t::SLOT_RED_BOTTOM_100)) {
		bonusData.leech.lifeLeech += HEALTH_LEECH_INCREASE;
	}
}

// SLOT_BLUE_TOP_100 = 19
void IOWheel::slotBlueTop100(const std::shared_ptr<Player> &player, uint16_t points, uint8_t, PlayerWheelMethodsBonusData &bonusData) const {
	bonusData.mitigation += MITIGATION_INCREASE * points;
	if (isMaxPointAddedToSlot(player, points, WheelSlots_t::SLOT_BLUE_TOP_100)) {
		bonusData.leech.manaLeech += MANA_LEECH_INCREASE;
	}
}

// SLOT_BLUE_TOP_75 = 20
void IOWheel::slotBlueTop75(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId)) {
		bonusData.stats.health += 3 * points;
	} else if (isPaladin(vocationCipId) || isMonk(vocationCipId)) {
		bonusData.stats.health += 2 * points;
	} else {
		bonusData.stats.health += 1 * points;
	}
	addRevelationMastery(player, bonusData, WheelSlots_t::SLOT_BLUE_TOP_75, WheelGemAffinity_t::Blue, points);
}

// SLOT_BLUE_50 = 21
void IOWheel::slotBlue50(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_BLUE_50, points, "Front Sweep");
		bonusData.stats.mana += 1 * points;
	} else if (isPaladin(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_BLUE_50, points, "Ethereal Barrage");
		bonusData.stats.mana += 3 * points;
	} else if (isSorcerer(vocationCipId) || isDruid(vocationCipId)) {
		if (isSorcerer(vocationCipId)) {
			for (const std::string &focusSpellName : getFocusSpells()) {
				addSpell(player, bonusData, WheelSlots_t::SLOT_BLUE_50, points, focusSpellName);
			}
		} else {
			addSpell(player, bonusData, WheelSlots_t::SLOT_BLUE_50, points, "Forked Thorns");
			addSpell(player, bonusData, WheelSlots_t::SLOT_BLUE_50, points, "Forked Glacier");
		}
		bonusData.stats.mana += 6 * points;
	} else {
		addSpell(player, bonusData, WheelSlots_t::SLOT_BLUE_50, points, "Chained Penance");
		bonusData.stats.mana += 2 * points;
	}
}

// SLOT_PURPLE_50 = 22
void IOWheel::slotPurple50(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId)) {
		bonusData.stats.health += 3 * points;
	} else if (isPaladin(vocationCipId) || isMonk(vocationCipId)) {
		bonusData.stats.health += 2 * points;
	} else {
		bonusData.stats.health += 1 * points;
	}
	addGemVessel(player, bonusData, WheelSlots_t::SLOT_PURPLE_50, points);
}

// SLOT_PURPLE_TOP_75 = 23
void IOWheel::slotPurpleTop75(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	bonusData.mitigation += MITIGATION_INCREASE * points;
	auto pointsInSlot = isMaxPointAddedToSlot(player, points, WheelSlots_t::SLOT_PURPLE_TOP_75);
	if (isKnight(vocationCipId)) {
		if (pointsInSlot) {
			bonusData.skills.melee += 1;
		}
	} else if (isPaladin(vocationCipId)) {
		if (pointsInSlot) {
			bonusData.skills.distance += 1;
		}
	} else if (isSorcerer(vocationCipId) || isDruid(vocationCipId)) {
		if (pointsInSlot) {
			bonusData.skills.magic += 1;
		}
	} else {
		if (pointsInSlot) {
			bonusData.skills.fist += 1;
		}
	}
}

// SLOT_PURPLE_TOP_100 = 24
void IOWheel::slotPurpleTop100(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId) || isMonk(vocationCipId)) {
		if (isKnight(vocationCipId)) {
			addSpell(player, bonusData, WheelSlots_t::SLOT_PURPLE_TOP_100, points, "Intense Wound Cleansing");
		} else {
			addSpell(player, bonusData, WheelSlots_t::SLOT_PURPLE_TOP_100, points, "Flurry of Blows");
		}
		bonusData.stats.capacity += 5 * points;
	} else if (isPaladin(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_PURPLE_TOP_100, points, "Divine Barrage");
		bonusData.stats.capacity += 4 * points;
	} else {
		if (isSorcerer(vocationCipId)) {
			addSpell(player, bonusData, WheelSlots_t::SLOT_PURPLE_TOP_100, points, "Energy Wave");
		} else {
			addSpell(player, bonusData, WheelSlots_t::SLOT_PURPLE_TOP_100, points, "Terra Wave");
		}
		bonusData.stats.capacity += 2 * points;
	}
}

// SLOT_BLUE_TOP_150 = 25
void IOWheel::slotBlueTop150(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId) || isMonk(vocationCipId)) {
		bonusData.stats.capacity += 5 * points;
	} else if (isPaladin(vocationCipId)) {
		bonusData.stats.capacity += 4 * points;
	} else {
		bonusData.stats.capacity += 2 * points;
	}
	if (isMaxPointAddedToSlot(player, points, WheelSlots_t::SLOT_BLUE_TOP_150)) {
		bonusData.leech.lifeLeech += HEALTH_LEECH_INCREASE;
	}
}

// SLOT_BLUE_MIDDLE_100 = 26
void IOWheel::slotBlueMiddle100(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	bonusData.mitigation += MITIGATION_INCREASE * points;
	if (isKnight(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_BLUE_MIDDLE_100, points, "Groundshaker");
	} else if (isPaladin(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_BLUE_MIDDLE_100, points, "Divine Dazzle");
	} else if (isSorcerer(vocationCipId) || isDruid(vocationCipId)) {
		if (isSorcerer(vocationCipId)) {
			addSpell(player, bonusData, WheelSlots_t::SLOT_BLUE_MIDDLE_100, points, "Death Echo");
		} else {
			addSpell(player, bonusData, WheelSlots_t::SLOT_BLUE_MIDDLE_100, points, "Heal Friend");
		}
	} else {
		addSpell(player, bonusData, WheelSlots_t::SLOT_BLUE_MIDDLE_100, points, "Mystic Repulse");
	}
}

// SLOT_BLUE_BOTTOM_75 = 27
void IOWheel::slotBlueBottom75(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId)) {
		bonusData.stats.health += 3 * points;
	} else if (isPaladin(vocationCipId) || isMonk(vocationCipId)) {
		bonusData.stats.health += 2 * points;
	} else {
		bonusData.stats.health += 1 * points;
	}
	addGemVessel(player, bonusData, WheelSlots_t::SLOT_BLUE_BOTTOM_75, points);
}

// SLOT_PURPLE_BOTTOM_75 = 28
void IOWheel::slotPurpleBottom75(const std::shared_ptr<Player> &player, uint16_t points, uint8_t, PlayerWheelMethodsBonusData &bonusData) const {
	bonusData.mitigation += MITIGATION_INCREASE * points;
	addRevelationMastery(player, bonusData, WheelSlots_t::SLOT_PURPLE_BOTTOM_75, WheelGemAffinity_t::Purple, points);
}

// SLOT_PURPLE_MIDDLE_100 = 29
void IOWheel::slotPurpleMiddle100(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId) || isMonk(vocationCipId)) {
		if (isKnight(vocationCipId)) {
			addSpell(player, bonusData, WheelSlots_t::SLOT_PURPLE_MIDDLE_100, points, "Shield Slam");
		} else {
			addSpell(player, bonusData, WheelSlots_t::SLOT_PURPLE_MIDDLE_100, points, "Mass Spirit Mend");
		}
		bonusData.stats.capacity += 5 * points;
	} else if (isPaladin(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_PURPLE_MIDDLE_100, points, "Strong Ethereal Spear");
		bonusData.stats.capacity += 4 * points;
	} else {
		if (isSorcerer(vocationCipId)) {
			for (const std::string &specialSpellName : InternalPlayerWheel::m_specialSpells) {
				addSpell(player, bonusData, WheelSlots_t::SLOT_PURPLE_MIDDLE_100, points, specialSpellName);
			}
		} else {
			addSpell(player, bonusData, WheelSlots_t::SLOT_PURPLE_MIDDLE_100, points, "Mass Healing");
		}
		bonusData.stats.capacity += 2 * points;
	}
}

// SLOT_PURPLE_TOP_150 = 30
void IOWheel::slotPurpleTop150(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId)) {
		bonusData.stats.mana += 1 * points;
	} else if (isPaladin(vocationCipId)) {
		bonusData.stats.mana += 3 * points;
	} else if (isSorcerer(vocationCipId) || isDruid(vocationCipId)) {
		bonusData.stats.mana += 6 * points;
	} else {
		bonusData.stats.mana += 2 * points;
	}
	addGemVessel(player, bonusData, WheelSlots_t::SLOT_PURPLE_TOP_150, points);
}

// SLOT_BLUE_200 = 31
void IOWheel::slotBlue200(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_BLUE_200, points, "Fierce Berserk");
		bonusData.stats.health += 3 * points;
		bonusData.stats.mana += 1 * points;
	} else if (isPaladin(vocationCipId)) {
		addSpell(player, bonusData, WheelSlots_t::SLOT_BLUE_200, points, "Divine Caldera");
		bonusData.stats.health += 2 * points;
		bonusData.stats.mana += 3 * points;
	} else if (isSorcerer(vocationCipId) || isDruid(vocationCipId)) {
		if (isSorcerer(vocationCipId)) {
			addSpell(player, bonusData, WheelSlots_t::SLOT_BLUE_200, points, "Great Fire Wave");
		} else {
			addSpell(player, bonusData, WheelSlots_t::SLOT_BLUE_200, points, "Strong Ice Wave");
		}
		bonusData.stats.health += 1 * points;
		bonusData.stats.mana += 6 * points;
	} else {
		addSpell(player, bonusData, WheelSlots_t::SLOT_BLUE_200, points, "Thousand Fist Blows");
		bonusData.stats.health += 2 * points;
		bonusData.stats.mana += 2 * points;
	}
}

// SLOT_BLUE_BOTTOM_150 = 32
void IOWheel::slotBlueBottom150(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId) || isMonk(vocationCipId)) {
		bonusData.stats.capacity += 5 * points;
	} else if (isPaladin(vocationCipId)) {
		bonusData.stats.capacity += 4 * points;
	} else {
		bonusData.stats.capacity += 2 * points;
	}
	addGemVessel(player, bonusData, WheelSlots_t::SLOT_BLUE_BOTTOM_150, points);
}

// SLOT_BLUE_BOTTOM_100 = 33
void IOWheel::slotBlueBottom100(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	bonusData.mitigation += MITIGATION_INCREASE * points;
	bool onSlot = isMaxPointAddedToSlot(player, points, WheelSlots_t::SLOT_BLUE_BOTTOM_100);
	if (isKnight(vocationCipId) && onSlot) {
		bonusData.skills.melee += 1;
	} else if (isPaladin(vocationCipId) && onSlot) {
		bonusData.skills.distance += 1;
	} else if (onSlot && (isSorcerer(vocationCipId) || isDruid(vocationCipId))) {
		bonusData.skills.magic += 1;
	} else if (isMonk(vocationCipId) && onSlot) {
		bonusData.skills.fist += 1;
	}
}

// SLOT_PURPLE_BOTTOM_100 = 34
void IOWheel::slotPurpleBottom100(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId) || isMonk(vocationCipId)) {
		bonusData.stats.capacity += 5 * points;
	} else if (isPaladin(vocationCipId)) {
		bonusData.stats.capacity += 4 * points;
	} else {
		bonusData.stats.capacity += 2 * points;
	}
	if (isMaxPointAddedToSlot(player, points, WheelSlots_t::SLOT_PURPLE_BOTTOM_100)) {
		bonusData.leech.manaLeech += MANA_LEECH_INCREASE;
	}
}

// SLOT_PURPLE_BOTTOM_150 = 35
void IOWheel::slotPurpleBottom150(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	if (isKnight(vocationCipId)) {
		bonusData.stats.mana += 1 * points;
	} else if (isPaladin(vocationCipId)) {
		bonusData.stats.mana += 3 * points;
	} else if (isSorcerer(vocationCipId) || isDruid(vocationCipId)) {
		bonusData.stats.mana += 6 * points;
	} else {
		bonusData.stats.mana += 2 * points;
	}
	if (isMaxPointAddedToSlot(player, points, WheelSlots_t::SLOT_PURPLE_BOTTOM_150)) {
		bonusData.leech.lifeLeech += HEALTH_LEECH_INCREASE;
	}
}

// SLOT_PURPLE_200 = 36
void IOWheel::slotPurple200(const std::shared_ptr<Player> &player, uint16_t points, uint8_t vocationCipId, PlayerWheelMethodsBonusData &bonusData) const {
	bool isPointsAtSlot = isMaxPointAddedToSlot(player, points, WheelSlots_t::SLOT_PURPLE_200);
	if (isKnight(vocationCipId)) {
		bonusData.stats.health += 3 * points;
		bonusData.stats.mana += 1 * points;
		if (isPointsAtSlot) {
			bonusData.instant.battleHealing = true;
		}
	} else if (isPaladin(vocationCipId)) {
		bonusData.stats.health += 2 * points;
		bonusData.stats.mana += 3 * points;
		if (isPointsAtSlot) {
			bonusData.instant.ballisticMastery = true;
		}
	} else if (isSorcerer(vocationCipId) || isDruid(vocationCipId)) {
		bonusData.stats.health += 1 * points;
		bonusData.stats.mana += 6 * points;
		if (isPointsAtSlot) {
			if (isSorcerer(vocationCipId)) {
				bonusData.instant.focusMastery = true;
			} else {
				bonusData.instant.runicMastery = true;
			}
		}
	} else {
		bonusData.stats.health += 2 * points;
		bonusData.stats.mana += 2 * points;
		if (isPointsAtSlot) {
			bonusData.instant.sanctuary = true;
		}
	}
}
