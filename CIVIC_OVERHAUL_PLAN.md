# Civic overhaul: plan for the first version

All numbers are starting values. They get adjusted after simulations and real games.

## Rules for the design

- Instability always increases. Civics only change how fast it grows and which crisis comes. No crisis can be avoided for good.
- The most historic combinations have synergies that players and the AI want to use, and each has a weak spot.
- Extractive civics are good at gold and production. They pay with research and great people, never with gold.
- There is no separate corruption effect. Maintenance, the price of civic changes and the instability from lost influence cover it.
- Maintenance percentages only belong to civics that should depend on the size of the empire.

**Crisis percentages** change how fast political, economic or health instability grows. All civics together can slow a type down by 50% at most.

## Government

| Civic | Technology | Upkeep | Effects | Crisis |
|---|---|---|---|---|
| Autocracy | Start | Low | +25% military production, +10% per later era (Industrial 65%, Modern 75%) · +1 happiness per military unit in a city, max. 2, +1 per later era (Industrial 6) · No culture flips · Cottages grow 50% slower | Political +10% |
| Dynasticism | Monarchy | High | No unhappiness in the capital, +2 happiness in all cities · +0.4 food in the capital for every other city | Political -15% |
| City States | Code of Laws | High | +2 happiness in the largest cities (4-6, depending on map size) · +2 commerce per specialist in those cities if they work at most 6 tiles · A world wonder in one city gives all other cities +25% production for 10 turns (Online speed) · +100% maintenance from distance, number of cities and colonies | Political +25% |
| Theocracy | Monotheism | High | +2 happiness from the state religion, -1 per other religion in a city · +1 gold from each state religion building · Double priest slots, +1 production per priest | Political -15% |
| Republic | Democracy | Medium | Cottages grow 50% faster · +1% commerce for every 3 turns without a crisis (Online speed), max. 20%; a crisis halves it, and leaving Republic loses it · Unhappiness in civs that aren't a Republic | Political -25% |
| One-Party State | Assembly Line | Medium | +25% production in all cities · Angry citizens still work and give 1 production each · Double spy slots · -25% great people | Political -10% |

## Organization

| Civic | Technology | Upkeep | Effects | Crisis |
|---|---|---|---|---|
| Direct Rule | Start | Low | +2 production from the palace | |
| Bureaucracy | Civil Service | High | -50% maintenance from number of cities · 2 free workers · +20% resource ratios | |
| Vassalage | Feudalism | Low | +2 production from castles · Forts give nearby cities +1 happiness and +5 culture · +2 experience for land units | Political +20% |
| Absolutism | Absolutism | Medium | +25% production in the capital · +5% gold in the capital per surplus happiness, max. 75% · -50% maintenance from distance | Political +10% |
| Representation | Constitution | Medium | +2 research and +1 culture per specialist · +1 production from towns | Political -15% |
| Totalitarianism | Fascism | Medium | +2 experience for all units · -50% war weariness · Conquered cities don't resist, and adjacent foreign culture is destroyed · 2 free spies in every city · -25% culture · +3 relations between authoritarian civs that both run it | Political -25% |

## Society

| Civic | Technology | Upkeep | Effects | Crisis |
|---|---|---|---|---|
| Slavery | Start | Medium | Slaves from conquered cities and new colonies · Sacrifice population to finish buildings, from the start of the game · +1 commerce from plantations · Can spread the Royal African Company and the East India Company · -10% research | Political +25% |
| Caste System | Priesthood | Low | Double artist and merchant slots · +1 happiness in all cities · Cottages grow 25% slower | Political -15% |
| Manorialism | Crop Rotation | Low | +1 commerce from farms, +1 food from pastures · Double production speed for granaries · Cottages grow 25% slower | Health -20% |
| Individualism | Liberalism | Medium | +1 commerce from towns · +25% great people · When a civ you know falls into a crisis, up to 10% of its citizens move to the happiest cities of civs with this civic | Economic +15% |
| Collectivism | Assembly Line | Medium | 50% of the surplus food in every city becomes production · +1 production from workshops · Double production speed for factories, coal plants and industrial parks | Economic -15% |
| Egalitarianism | Medicine | High | 1 free specialist in every city · +50% culture · Double artist and scientist slots · Double production speed for hospitals | Health -25% |

## Economy

| Civic | Technology | Upkeep | Effects | Crisis |
|---|---|---|---|---|
| Reciprocity | Start | Low | None | Economic -25% |
| Redistribution | Code of Laws | Medium | +1 food from granaries · +25% world wonder production | Health -25% |
| Guilds | Guilds | Low | +1 gold per specialist · Double production speed for markets, grocers and harbors | Economic -15% |
| Mercantilism | Banking | Low | +3 gold in the capital per happiness resource · +200% trade through the capital, +100% domestic sea trade · +100% production of ships · No foreign trade | Political +10% |
| Free Market | Economics | Low | +1 trade route per city, +50% trade income · Buy buildings with gold · Double merchant slots, +1 gold per merchant · -34% corporation maintenance | Economic +25% |
| Central Planning | Utopia | Medium | 10% of the research in every city becomes production · +2 commerce from workshops, +1 food from watermills, -1 commerce from towns · -25% resource ratios · No foreign corporations | Economic -25%, health +30% |

## Religion

| Civic | Technology | Upkeep | Effects | Crisis |
|---|---|---|---|---|
| Pantheon | Start | Medium | No state religion · -1 happiness per religion in a city | |
| Organized Religion | Polytheism | High | State religion, -1 happiness per other religion in a city · +30% building production with the state religion · Missionaries don't need monasteries | Health -15% |
| Scholasticism | Philosophy | Medium | State religion, -1 happiness per other religion in a city · +75% great people with the state religion · Double production speed for libraries and universities | |
| Fanaticism | Divine Right | Medium | State religion, -1 happiness per other religion in a city · +25% unit production with the state religion · Other religions can't spread · No war weariness against civs with another state religion, conquered cities adopt the state religion, and peace treaties with those civs last half as long | Political +10% |
| Secularism | Liberalism | Low | No state religion · +10% research · No instability when religions spread | |
| State Atheism | Utopia | Low | No state religion, religions can't spread, -1 happiness per religion in a city · Every city can dissolve its religious buildings once for 15 production per citizen (scales with game speed) · +20% espionage · -10% unhappiness from overcrowding | |

## Military

| Civic | Technology | Upkeep | Effects | Crisis |
|---|---|---|---|---|
| Militia | Start | Low | +25% experience inside your borders · Double production speed for walls | |
| Professional Army | Metal Casting | Low | +2 experience for all units · -25% upgrade costs | |
| Warrior Code | Horseback Riding | Low | +75% great generals · +200% gold from pillaging · No supply costs for units abroad · Double production speed for barracks and stables · +20% unhappiness from overcrowding | Political +10% |
| Mercenaries | Currency | Low | Buy military units with gold, even without the needed resources · They start with Mercenary, Combat I and Combat II, but get no experience from buildings | Economic +20% |
| Levy Armies | Feudalism | Low | 15 free units · Food also produces melee units · Double production speed for castles | Health +15% |
| Conscription | Nationalism | Medium | Draft 2 units per turn (varies with map size) · 5 free units, plus 15% of the population | Political -10% |

## Ideologies

Conservatism and Fascism merge into **Authoritarianism**. It is the default ideology. The Fascism technology stays.

With #33, only the Reform after a crisis allows a change to another ideology. A golden age no longer does.

| Ideology | Source of instability | Crisis |
|---|---|---|
| Authoritarianism | Each new technology: 3 political in the Ancient Era, +2 per later era | Civil war |
| Liberalism | Each turn without economic growth: 5 economic (12 today) | Inflation |
| Communism | Each city that starves or doesn't grow: 3 health per turn | Famine |

**Relations**

- Different ideology: -4, as today.
- Same ideology: +2 for liberal and communist civs, nothing for authoritarian civs.
- Authoritarian civs that both run Totalitarianism: +3. The government civic doesn't matter.

**Olympiastadion:** needs Totalitarianism instead of the fascist ideology, and counts 25% of the combat experience of other authoritarian civs (50% of fascist civs today).

**Influence of the civics.** Religion and military civics have none. An authoritarian civ should become communist more easily than liberal: with fewer changed civics, or with at least as many ways to do it.

| Civic | Authoritarianism | Liberalism | Communism |
|---|---|---|---|
| Autocracy | 3 | -9 | 0 |
| Dynasticism | 7 | -5 | -2 |
| City States | 2 | -5 | -3 |
| Theocracy | 7 | -5 | -4 |
| Republic | -3 | 5 | 2 |
| One-Party State | 5 | -10 | 5 |
| Direct Rule | 5 | -3 | 0 |
| Bureaucracy | 3 | 0 | 0 |
| Vassalage | 3 | -10 | -5 |
| Absolutism | 5 | -4 | 0 |
| Representation | 2 | 2 | 0 |
| Totalitarianism | 7 | -15 | 0 |
| Slavery | 3 | -8 | -1 |
| Caste System | 3 | -5 | -1 |
| Manorialism | 3 | -5 | -1 |
| Individualism | -2 | 5 | -10 |
| Collectivism | 0 | -5 | 5 |
| Egalitarianism | -5 | 3 | 3 |
| Reciprocity | 0 | 0 | -2 |
| Redistribution | 0 | -2 | -2 |
| Guilds | 1 | 0 | -2 |
| Mercantilism | 3 | -3 | 0 |
| Free Market | 1 | 5 | -5 |
| Central Planning | -2 | -7 | 10 |

## How the communist civics work together

Farms feed the factory towns, science pays for the factories, and people who are unhappy about shortages work anyway.

It fails without a timer. Every turn costs a part of the research, so the civ falls behind in technology. Resources then get scarcer for its growing population, more citizens get angry, and each of them adds political instability. The Reform after the next crisis is the chance to leave.

- The production from research is a share of what each city makes, so it depends neither on the map size nor on conquered resources. Factories don't increase it.
- Production that a city turns back into research never counts twice.
- Collectivism creates no food either. Half of the surplus becomes production before a city grows, so its cities grow more slowly. With a surplus of 1, a city still grows.

## Historic combinations

| Combination | Civics | Political | Economic | Health | Weak spot |
|---|---|---|---|---|---|
| Palace state | Dynasticism, Direct Rule, Slavery, Redistribution, Pantheon, Militia | +10% | 0 | -25% | Slave revolts |
| Steppe empire | Autocracy, Direct Rule, Slavery, Reciprocity, Pantheon, Warrior Code | +45% | -25% | 0 | Civil war |
| Imperial bureaucracy | Dynasticism, Bureaucracy, Caste System, Redistribution, Scholasticism, Professional Army | -30% | 0 | -25% | Inflation |
| Feudal | Dynasticism, Vassalage, Manorialism, Guilds, Organized Religion, Levy Armies | +5% | -15% | -20% | Civil war |
| Colonial absolutism | Dynasticism, Absolutism, Slavery, Mercantilism, Fanaticism, Professional Army | +40% | 0 | 0 | Civil war |
| Liberal | Republic, Representation, Individualism, Free Market, Secularism, Professional Army | -40% | +40% | 0 | Inflation |
| Communist | One-Party State, Totalitarianism, Collectivism, Central Planning, State Atheism, Conscription | -45% | -40% | +30% | Famine |
| Fascist | One-Party State, Totalitarianism, Collectivism, Mercantilism, Fanaticism, Conscription | -25% | -15% | 0 | New technologies |
| Fascist with one ruler | Autocracy instead of One-Party State | -5% | -15% | 0 | New technologies |

## Existing instability rules that depend on civics

These stay as they are, unless noted. Civic texts should mention them.

- **Lost influence:** 2 political for each point the current ideology loses. Not with the Progressive trait, and not when a spy changes the civic.
- **Slavery:** each sacrifice adds 1 political and causes temporary unhappiness. When one of the two colonial companies spreads to another civ, that civ gets 1 economic.
- **Religions:** a religion that isn't the state religion adds 1 political when it spreads. With Pantheon that is every religion. Fanaticism and State Atheism stop it, because those religions can't spread. New: Secularism gets none.
- **Angry citizens** add 3 political each. Civics that change happiness therefore change instability too: Autocracy when troops leave, Conscription after a draft, Warrior Code in crowded cities, Republic in other civs, and -1 happiness per religion.
- **Low gold reserves** add 1 to 3 economic per turn. Free Market, Mercenaries and paid civic changes use them up.
- **Growth** adds 1 health per new citizen, so food civics add a little.
- **Levy Armies under Communism:** a city that turns its food into units counts as a food shortage.
- **Central Planning:** foreign corporations can't spread, so they add nothing.

## What the DLL needs

1. Crisis percentages for each civic. Instability has to be counted in hundredths, because many sources only add 1.
2. Autocracy's military production and happiness limit that grow with the eras.
3. Three ideologies instead of four, with one influence value less per civic.
4. The relations bonus of Totalitarianism.
5. No instability from religions under Secularism.
6. 5 instead of 12 for Liberalism without economic growth.
7. AI: rate crisis percentages and Autocracy's growth. Today the AI ignores instability when it rates civics.

8. Research that becomes production, production from angry citizens and from surplus food. The AI rates all of them.

All other effects exist already and only need XML.

## What else has to change

- Civics of each civilization at the start, and favorite civics of the leaders
- Corporations that need a civic to spread
- Unique powers that name a civic: Greece gets its Great Engineer from One-Party State. For Carthage, Autocracy leaves no legacy anymore, because the starting government never does. Also plus the technology boosts from Secularism and Industrialism
- Random events that name a civic. `CvRandomEventInterface.py` also uses the key `CIVICOPTION_LABOR`, so that key stays.
- Civic, strategy and Civilopedia texts, and the text about ideologies
- Tests and their fixtures
- Old saves won't work

## Order of work

1. Done on `feature/civic-overhaul`: bring together master, #11 and #33. Food sharing (#43) isn't part of it: its version of Dynasticism and Collectivism is on the local branch `feature/civic-overhaul-with-food-sharing`.
2. Done: merge the two ideologies, with tests.
3. Done: the relations bonus of Totalitarianism, and the new rules of the Olympiastadion.
4. Done: new list of 36 civics in XML with existing effects, texts, start civics and favorite civics.
5. Done: crisis percentages and the other new rules, with tests.
6. AI, then simulations: how often each civic is used in each era, which crises come and how often, and whether the historic combinations are played.

## What to watch in simulations

- Is sacrificing population from the first turn too strong?
- Everybody starts with Slavery, and ending it boosts the Liberalism technology. Is that too easy now?
- Greece can choose every government after Writing. Is One-Party State too strong that early?
- Autocracy and Caste System together let cottages grow 75% slower. Is that too harsh?
- Is Autocracy still used in the late game, but not by everyone?
- Do small civs survive a civil war? In a test game, a civ with three cities was wiped out within seven turns.
- Does the easy way from a monarchy to a modern dictatorship need a higher price?
- Is Individualism worth it with two effects?
- Does Totalitarianism create blocs that fight together?

## Ideas for later

- A One-Party State that gets weaker over time
- Income from trade routes that pass through your own land
- City States that fight each other
