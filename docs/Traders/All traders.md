# All traders

Every trader in the simulation has its own page here. How traders work in general, including waking, the inbox and
sending orders, is in [[Trader]], and the pages here only cover what is different about each one.

Code: `simulation/traders/`

| Trader           | What it does                                                   |
| ---------------- | -------------------------------------------------------------- |
| [[Noise trader]] | Places and cancels orders at random, with no view on the price |

## What a page covers

Each page uses the same headings, so that two traders can be compared side by side.

| Heading | What goes there |
| --- | --- |
| Why it exists | What the market would be missing without it |
| What it remembers | Its state, and which messages change it |
| What it does when it wakes | The rules in `act()`, in the order they are applied |
| Settings | Every number that could be changed, and its value now |
| What to expect | How it behaves in a run, including anything surprising that follows from its rules |
