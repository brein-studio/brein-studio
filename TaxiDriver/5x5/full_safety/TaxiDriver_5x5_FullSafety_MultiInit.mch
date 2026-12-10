/*
 * Taxi Driver benchmark: 5x5, FullSafety, MultiInit.
 * Danger cells are forbidden; all enabled moves are deterministic.
 * Coordinates start at zero; y increases northwards.
 * Initial states: 252 (passenger and destination distinct).
 */
MACHINE
    TaxiDriver_5x5_FullSafety_MultiInit
DEFINITIONS
    SET_PREF_MAX_INITIALISATIONS == 1000;
    maxX == 4;
    maxY == 4;
    locCount == 4;
    locX == {1|->0, 2|->4, 3|->0, 4|->3};
    locY == {1|->4, 2|->4, 3|->0, 4|->0};
    Danger == {2|->4, 1|->2, 2|->2, 2|->0}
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
    & (taxiX |-> taxiY) /: Danger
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
reward <-- south =
PRE
    delivered = 0 & taxiY > 0
    & (taxiX |-> (taxiY - 1)) /: Danger
THEN
    taxiY := taxiY - 1 || reward := -1
END;
reward <-- north =
PRE
    delivered = 0 & taxiY < maxY
    & (taxiX |-> (taxiY + 1)) /: Danger
THEN
    taxiY := taxiY + 1 || reward := -1
END;
reward <-- east =
PRE
    delivered = 0 & taxiX < maxX
    & ((taxiX + 1) |-> taxiY) /: Danger
THEN
    taxiX := taxiX + 1 || reward := -1
END;
reward <-- west =
PRE
    delivered = 0 & taxiX > 0
    & ((taxiX - 1) |-> taxiY) /: Danger
THEN
    taxiX := taxiX - 1 || reward := -1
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
