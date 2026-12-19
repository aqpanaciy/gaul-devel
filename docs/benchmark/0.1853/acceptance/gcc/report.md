# K6 regression check

Overall outcome **pass**

| Scenario | Outcome | First difference or timing ratios |
|---|---|---|
| clean | pass | 1.0054 |
| lookup | regression | id_calls 100 → 101 |
| shift | regression | shifts 2475 → 2549 |
| evaluation | regression | calls 1 → 2 |
| stability | regression | id 272 → 203 |
| slow | regression | 3.2832, 3.2687 |
| replay | pass | 0.9894 |
