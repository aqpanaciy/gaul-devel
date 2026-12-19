# K6 regression check

Overall outcome **pass**

| Scenario | Outcome | First difference or timing ratios |
|---|---|---|
| clean | pass | 0.9990 |
| lookup | regression | id_calls 100 → 101 |
| shift | regression | shifts 2475 → 2549 |
| evaluation | regression | calls 1 → 2 |
| stability | regression | id 272 → 203 |
| slow | regression | 3.3001, 3.3050 |
| replay | pass | 1.0000 |
