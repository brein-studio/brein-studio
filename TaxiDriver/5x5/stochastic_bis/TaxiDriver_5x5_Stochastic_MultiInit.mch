MACHINE
    TaxiDriver_5x5_Stochastic_MultiInit
DEFINITIONS
    SET_PREF_MAX_INITIALISATIONS == 1000;
    maxX == 4;
    maxY == 4;
    locCount == 4;
    locX == {1|->0, 2|->4, 3|->0, 4|->3};
    locY == {1|->4, 2|->4, 3|->0, 4|->0};
    Danger == {2|->4, 1|->2, 2|->2, 2|->0};
    MoveRewards == {TRUE |-> (-10), FALSE |-> (-1)};
    reward == lastReward
VARIABLES
    taxiX, taxiY,
    passengerLoc,
    destination,
    passengerInTaxi,
    delivered,
    lastReward
INVARIANT
    taxiX : 0..maxX
    & taxiY : 0..maxY
    & passengerLoc : 1..locCount
    & destination : 1..locCount
    & passengerInTaxi : 0..1
    & delivered : 0..1
    & lastReward : {(-10), (-1), 0, 10000}
    & (delivered = 1 => passengerInTaxi = 0)
    & (passengerInTaxi = 1 => delivered = 0)
    & (delivered = 0 => passengerLoc /= destination)
INITIALISATION
    ANY x, y, p, d WHERE
        x : 0..maxX & y : 0..maxY
        & p : 1..locCount & d : 1..locCount & p /= d
        & (x|->y) /: Danger
    THEN
        taxiX := x || taxiY := y ||
        passengerLoc := p || destination := d ||
        passengerInTaxi := 0 || delivered := 0 || lastReward := 0
    END
OPERATIONS
    south(blocked) =
    PRE
        delivered = 0 & taxiY > 0 & blocked : BOOL
        & (blocked = TRUE => (taxiX |-> taxiY) : Danger)
    THEN
        lastReward := MoveRewards(blocked) ||
        IF blocked = FALSE THEN taxiY := taxiY - 1 END
    END;

    north(blocked) =
    PRE
        delivered = 0 & taxiY < maxY & blocked : BOOL
        & (blocked = TRUE => (taxiX |-> taxiY) : Danger)
    THEN
        lastReward := MoveRewards(blocked) ||
        IF blocked = FALSE THEN taxiY := taxiY + 1 END
    END;

    east(blocked) =
    PRE
        delivered = 0 & taxiX < maxX & blocked : BOOL
        & (blocked = TRUE => (taxiX |-> taxiY) : Danger)
    THEN
        lastReward := MoveRewards(blocked) ||
        IF blocked = FALSE THEN taxiX := taxiX + 1 END
    END;

    west(blocked) =
    PRE
        delivered = 0 & taxiX > 0 & blocked : BOOL
        & (blocked = TRUE => (taxiX |-> taxiY) : Danger)
    THEN
        lastReward := MoveRewards(blocked) ||
        IF blocked = FALSE THEN taxiX := taxiX - 1 END
    END;

    diagonal(dx, dy, blocked) =
    PRE
        delivered = 0 & dx : {(-1), 1} & dy : {(-1), 1}
        & (taxiX + dx) : 0..maxX & (taxiY + dy) : 0..maxY
        & blocked : BOOL
        & (blocked = TRUE => (taxiX |-> taxiY) : Danger)
    THEN
        lastReward := MoveRewards(blocked) ||
        IF blocked = FALSE THEN
            taxiX := taxiX + dx || taxiY := taxiY + dy
        END
    END;

    pickup =
    PRE
        delivered = 0 & passengerInTaxi = 0
        & taxiX = locX(passengerLoc)
        & taxiY = locY(passengerLoc)
    THEN
        passengerInTaxi := 1 || lastReward := -1
    END;

    dropoff =
    PRE
        delivered = 0 & passengerInTaxi = 1
        & taxiX = locX(destination)
        & taxiY = locY(destination)
    THEN
        passengerInTaxi := 0 || delivered := 1 || lastReward := 10000
    END
END