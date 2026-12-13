MACHINE EnergyManagement
SETS
    LEVEL = {low, normal, high}
DEFINITIONS
    SET_PREF_MAX_OPERATIONS == 1001;
    TIME_SLOTS == 1..24;
    BATTERY_CAPACITY == 6;
    MAX_CHARGE == 2;
    MAX_DISCHARGE == 2;
    WEAR_COST_PER_KWH == 1;
    MAX_COST == (4 * (7 + MAX_CHARGE) + WEAR_COST_PER_KWH * max({MAX_CHARGE, MAX_DISCHARGE}));

    /* Time slot 1 starts at midnight. Energy is measured in kWh per slot.
       Demand rises in the morning and peaks in the evening. Solar
       production peaks around noon. The tariff is lower at night and
       higher in the evening. Tariffs and battery wear costs use the
       same monetary unit. */
    NOMINAL_DEMAND(cc) ==
        ([2,2,2,2,2,3,4,5,5,4,4,4,4,4,4,4,5,5,6,6,5,4,3,2])(cc);
    NOMINAL_SOLAR(cc) ==
        ([0,0,0,0,0,0,0,1,2,3,4,5,5,4,3,2,1,0,0,0,0,0,0,0])(cc);
    TARIFF(cc) ==
        ([1,1,1,1,1,1,2,3,3,2,2,2,2,2,2,2,3,4,4,4,3,2,1,1])(cc);
    LEVEL_OFFSET(nn) == ({low |-> (-1), normal |-> 0, high |-> 1})(nn)
VARIABLES
    time_slot, battery_level, demand, solar, reward
INVARIANT
    time_slot : TIME_SLOTS &
    battery_level : 0..BATTERY_CAPACITY &
    demand : (NOMINAL_DEMAND(time_slot) - 1)..(NOMINAL_DEMAND(time_slot) + 1) &
    solar : (NOMINAL_SOLAR(time_slot) - min({1, NOMINAL_SOLAR(time_slot)}))..
              (NOMINAL_SOLAR(time_slot) + min({1, NOMINAL_SOLAR(time_slot)})) &
    reward : (-MAX_COST)..0
INITIALISATION
    ANY initial_battery_level, initial_demand_level, initial_solar_level WHERE
        initial_battery_level : {0, 3, BATTERY_CAPACITY} &
        initial_demand_level : LEVEL &
        initial_solar_level : LEVEL
    THEN
        time_slot, battery_level, demand, solar, reward :=
            1, initial_battery_level,
            NOMINAL_DEMAND(1) + LEVEL_OFFSET(initial_demand_level),
            NOMINAL_SOLAR(1) + min({1, NOMINAL_SOLAR(1)}) * LEVEL_OFFSET(initial_solar_level),
            0
    END
OPERATIONS
    /* The agent observes current demand and solar production and chooses delta.
       A positive delta charges the battery, a negative delta discharges it,
       and zero is always possible. Discharging must not cause grid export.
       Battery efficiency is assumed to be 100%. The grid covers any deficit
       and surplus solar production is curtailed. Wear is charged per kWh
       stored in or discharged from the battery.

       In SimB, group instances of this operation by delta. For the chosen
       delta, the last two parameters describe the joint environmental
       outcome for the next time slot. All nine pairs are admissible for
       each enabled delta. At night, all three solar levels yield zero.

       The reward is the negative cost of the time slot just processed.
       Maximizing discounted rewards minimizes discounted grid and wear
       costs. The battery level is retained at midnight, and no cumulative
       cost variable enlarges the state space. */
    manage_slot(delta, next_demand_level, next_solar_level) =
        PRE
            delta : (-MAX_DISCHARGE)..MAX_CHARGE &
            battery_level + delta : 0..BATTERY_CAPACITY &
            (delta < 0 => 0 <= demand + delta - solar) &
            next_demand_level : LEVEL &
            next_solar_level : LEVEL
        THEN
            battery_level := battery_level + delta ||
            reward := -(TARIFF(time_slot) * max({0, demand + delta - solar})
                        + WEAR_COST_PER_KWH * max({delta, -delta})) ||
            time_slot := (time_slot mod card(TIME_SLOTS)) + 1 ||
            demand := NOMINAL_DEMAND((time_slot mod card(TIME_SLOTS)) + 1)
                       + LEVEL_OFFSET(next_demand_level) ||
            solar := NOMINAL_SOLAR((time_slot mod card(TIME_SLOTS)) + 1)
                       + min({1, NOMINAL_SOLAR((time_slot mod card(TIME_SLOTS)) + 1)})
                         * LEVEL_OFFSET(next_solar_level)
        END
END
