# Temple Helper 0.1.1

A read-only POEFixer overlay for the English Temple Console. Open Room Cards and hover a named reward, such as the unique in Ancient Reliquary Vault. Look below the card name in the left column. The overlay never moves the mouse, places rooms or trades.

- A confirmed reward shows its POEFixer price in Divine Orbs and a weight out of 1,000. Each Divine adds 100 points, rounded to the nearest point and capped at 999 until the price reaches 10 Divines. Prices at or above 10 receive 1,000.
- The plugin looks up the reward by name. When necessary it converts Chaos or Exalted values using POEFixer rates. A missing quote shows **Price unavailable**. The quote is a reference price and cannot account for specific rolls.
- The unique vault prompts for hover until the console exposes its item. A revealed reward stays with its card while the same list remains visible. A list change or closing the console clears the association.
- Other recognized rooms show editable personal weights. These are suggested priorities, independent of price or placement. Adjust them and the label offset in Temple Helper settings. Settings stay in weights.ini. Room names were checked against [PoE2DB](https://poe2db.tw/Atziris_Temple).

The scanner uses visible English text and screen rectangles. A different UI scale, inaccessible tooltip text or an unfamiliar reward phrase may prevent detection. Settings retain the last vault hover counts and matched item. If the tooltip is inaccessible, type the exact item name into Manual price check. If the screen shows no cards, check that the Room Cards panel is expanded. The plugin does not plan a route or estimate destabilisation.

Build with build.ps1 on Windows with MSVC x64 and the Windows SDK. The script verifies the pinned POEFixer SDK, tests simulated cards and prices, and packages Plugins/poe_templeHelper/poe_templeHelper.dll. Tagging v0.1.1 triggers the GitHub Actions release workflow once hosted.
