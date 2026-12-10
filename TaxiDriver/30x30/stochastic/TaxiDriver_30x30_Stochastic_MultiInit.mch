/*
 * Taxi Driver benchmark: 30x30, Stochastic, MultiInit.
 * Danger cells can be entered. A move from danger may be blocked (see SimB profile).
 * Coordinates start at zero; y increases northwards.
 * Initial states: 9072 (passenger and destination distinct).
 */
MACHINE
    TaxiDriver_30x30_Stochastic_MultiInit
DEFINITIONS
    SET_PREF_MAX_INITIALISATIONS == 10000;
    maxX == 29;
    maxY == 29;
    locCount == 4;
    locX == {1|->0, 2|->29, 3|->0, 4|->23};
    locY == {1|->29, 2|->29, 3|->0, 4|->0};
    Danger == {2|->29, 7|->29, 12|->29, 17|->29, 22|->29, 27|->29, 1|->27, 2|->27, 6|->27, 7|->27,
              11|->27, 12|->27, 16|->27, 17|->27, 21|->27, 22|->27, 26|->27, 27|->27, 2|->25, 7|->25,
              12|->25, 17|->25, 22|->25, 27|->25, 2|->24, 7|->24, 12|->24, 17|->24, 22|->24, 27|->24,
              1|->22, 2|->22, 6|->22, 7|->22, 11|->22, 12|->22, 16|->22, 17|->22, 21|->22, 22|->22,
              26|->22, 27|->22, 2|->20, 7|->20, 12|->20, 17|->20, 22|->20, 27|->20, 2|->19, 7|->19,
              12|->19, 17|->19, 22|->19, 27|->19, 1|->17, 2|->17, 6|->17, 7|->17, 11|->17, 12|->17,
              16|->17, 17|->17, 21|->17, 22|->17, 26|->17, 27|->17, 2|->15, 7|->15, 12|->15, 17|->15,
              22|->15, 27|->15, 2|->14, 7|->14, 12|->14, 17|->14, 22|->14, 27|->14, 1|->12, 2|->12,
              6|->12, 7|->12, 11|->12, 12|->12, 16|->12, 17|->12, 21|->12, 22|->12, 26|->12, 27|->12,
              2|->10, 7|->10, 12|->10, 17|->10, 22|->10, 27|->10, 2|->9, 7|->9, 12|->9, 17|->9,
              22|->9, 27|->9, 1|->7, 2|->7, 6|->7, 7|->7, 11|->7, 12|->7, 16|->7, 17|->7,
              21|->7, 22|->7, 26|->7, 27|->7, 2|->5, 7|->5, 12|->5, 17|->5, 22|->5, 27|->5,
              2|->4, 7|->4, 12|->4, 17|->4, 22|->4, 27|->4, 1|->2, 2|->2, 6|->2, 7|->2,
              11|->2, 12|->2, 16|->2, 17|->2, 21|->2, 22|->2, 26|->2, 27|->2, 2|->0, 7|->0,
              12|->0, 17|->0, 22|->0, 27|->0}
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
