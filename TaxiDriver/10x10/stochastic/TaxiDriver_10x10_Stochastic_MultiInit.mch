/*
 * Taxi Driver benchmark: 10x10, Stochastic, MultiInit.
 * Danger cells can be entered. A move from danger may be blocked (see SimB profile).
 * Coordinates start at zero; y increases northwards.
 * Initial states: 1008 (passenger and destination distinct).
 */
MACHINE
    TaxiDriver_10x10_Stochastic_MultiInit
DEFINITIONS
    SET_PREF_MAX_INITIALISATIONS == 10000;
    maxX == 9;
    maxY == 9;
    locCount == 4;
    locX == {1|->0, 2|->9, 3|->0, 4|->8};
    locY == {1|->9, 2|->9, 3|->0, 4|->0};
    Danger == {2|->9, 7|->9, 1|->7, 2|->7, 6|->7, 7|->7, 2|->5, 7|->5, 2|->4, 7|->4,
              1|->2, 2|->2, 6|->2, 7|->2, 2|->0, 7|->0}
VARIABLES
    taxiX, taxiY,
    passengerLoc,
    destination,
    passengerInTaxi,
    delivered
INVARIANT
    taxiX : 0..maxX
    & taxiY : 0..maxY
    & passengerLoc : 1..locCount
    & destination : 1..locCount
    & passengerInTaxi : 0..1
    & delivered : 0..1

    /* consistency: once delivered, passenger is no longer in taxi */
    & (delivered = 1 => passengerInTaxi = 0)

    /* consistency: if passenger is in taxi, delivery is not completed */
    & (passengerInTaxi = 1 => delivered = 0)

    /* passenger and destination are distinct before delivery */
    & (delivered = 0 => passengerLoc /= destination)
INITIALISATION
    ANY x, y, p, d WHERE
        x : 0..maxX & y : 0..maxY
        & p : 1..locCount & d : 1..locCount & p /= d
        & (x|->y) /: Danger
    THEN
        taxiX := x || taxiY := y ||
        passengerLoc := p || destination := d ||
        passengerInTaxi := 0 || delivered := 0
    END
OPERATIONS
reward <-- south(blocked) =
PRE
    delivered = 0 & taxiY > 0 & blocked : BOOL
    & (blocked = TRUE => (taxiX |-> taxiY) : Danger)
THEN
    IF 
        blocked = TRUE THEN reward := -10
    ELSE 
        taxiY := taxiY - 1 || reward := -1 
    END
END;

reward <-- north(blocked) =
PRE
    delivered = 0 & taxiY < maxY & blocked : BOOL
    & (blocked = TRUE => (taxiX |-> taxiY) : Danger)
THEN
    IF blocked = TRUE THEN reward := -10
    ELSE taxiY := taxiY + 1 || reward := -1 END
END;
reward <-- east(blocked) =
PRE
    delivered = 0 & taxiX < maxX & blocked : BOOL
    & (blocked = TRUE => (taxiX |-> taxiY) : Danger)
THEN
    IF blocked = TRUE THEN reward := -10
    ELSE taxiX := taxiX + 1 || reward := -1 END
END;
reward <-- west(blocked) =
PRE
    delivered = 0 & taxiX > 0 & blocked : BOOL
    & (blocked = TRUE => (taxiX |-> taxiY) : Danger)
THEN
    IF blocked = TRUE THEN reward := -10
    ELSE taxiX := taxiX - 1 || reward := -1 END
END;
reward <-- pickup =
PRE
    delivered = 0 & passengerInTaxi = 0
    & taxiX = locX(passengerLoc)
    & taxiY = locY(passengerLoc)
THEN
    passengerInTaxi := 1 ||
    reward := -1
END;
reward <-- dropoff =
PRE
    delivered = 0 & passengerInTaxi = 1
    & taxiX = locX(destination)
    & taxiY = locY(destination)
THEN
    passengerInTaxi := 0 ||
    delivered := 1 ||
    reward := 1000
END
END
