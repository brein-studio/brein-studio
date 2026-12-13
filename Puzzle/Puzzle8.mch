MACHINE Puzzle8
DEFINITIONS
    /* Le puzzle est résolu dans l'ordre 1 2 3 4 5 6 7 8 vide. */
    GOAL == (board = (id(1..8) \/ {9 |-> 0}))
VARIABLES
    board
INVARIANT
    board : (1..9) >->> (0..8)
INITIALISATION
    board := id(1..8) \/ {9 |-> 0}
OPERATIONS
    reward <-- Move(tile) =
        PRE
            tile : 1..8
        THEN
            ANY p, q WHERE
                p : 1..9 & q : 1..9 &
                board(p) = tile & board(q) = 0 &
                (p + 3 = q or q + 3 = p or
                 (p + 1 = q & p /: {3, 6}) or
                 (q + 1 = p & q /: {3, 6}))
            THEN
                board := board <+ {p |-> 0, q |-> tile} ||
                reward := -1
            END
        END
END