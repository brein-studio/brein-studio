# BRein Studio

Specification-Driven Safe Reinforcement Learning.

This page provides publicly available environments ready to be used with BRein Studio.

Available environments:

- **TaxiDriver:** provides 12 ready-to-use models, combining three grid sizes (5×5, 10×10, 30×30), two movement semantics (full safety and stochastic) and two initialization modes (one and multiple initial states). Users can start with a small deterministic environment and progressively introduce stochastic behavior, multiple initial states and larger state spaces.
- **Puzzle8:** provides a formal B specification of the classical 8-puzzle, with 181,440 reachable states and 483,840 transitions. This environment illustrates the ability of BRein Studio to compute optimal policies over large state spaces, solve the puzzle from any reachable configuration, and generate standalone C and Python executors capable of applying the computed policies independently of BRein Studio and ProB.

Contact: [Akram.Idani@univ-grenoble-alpes.fr](mailto:Akram.Idani@univ-grenoble-alpes.fr)

Copyright (c) 2026 Université Grenoble Alpes.\
All rights reserved.