# Ocean Route Navigator

A maritime route visualization system built in C++ with SFML. You pick two ports, choose an algorithm, and watch a ship sail the optimal path across an interactive world map. Built from scratch for a Data Structures course — no STL containers used anywhere.

---

## What is this?

An interactive map-based tool for finding and visualizing shipping routes between ports. It reads real route and port data from text files, builds a weighted graph, and runs pathfinding algorithms to find the best route. The ship then animates along the path in real time.

---

## Features

- **Dijkstra and A* pathfinding** for shortest/optimal route calculation
- **Multi-leg routing** so you can plan routes through multiple stops
- **Docking queue system** that manages ship arrivals at busy ports
- **Animated ship simulation** that sails along the computed route on a world map
- **Interactive UI** with buttons, dropdowns, and sliders built with SFML
- **Route preferences** including port filtering, company filtering, and time constraints
- **Port charges** loaded from file and factored into routing decisions
- **Date and time tracking** for arrival estimates at each port

---

## Custom Data Structures

Everything is implemented from scratch with no STL containers:

- `DynamicArray` — resizable array with copy constructor and assignment operator
- `HashMap` — hash map with chaining for port and route lookups
- `Queue` — linked list based FIFO queue for docking management
- `PriorityQueue` — min-heap for Dijkstra and A* open sets
- `LinkedList` — general purpose linked list

---

## How to Run

> Windows only (tested with SFML 2.x). Make sure SFML is installed and linked.

**Compile:**
```bash
g++ -std=c++17 main.cpp -lsfml-graphics -lsfml-window -lsfml-system -O2 -o OceanRouteNav
```

**Run:**
```bash
./OceanRouteNav
```

All required files must be in the same folder as the executable:
- `map.png` — world map background
- `arial.ttf` — UI font
- `Routes.txt` — port connections and distances
- `PortCharges.txt` — docking fees per port

---

## Project Structure

```
main.cpp          # entire project: data structures, graph, algorithms, UI, simulation
map.png           # world map used as the visualization background
arial.ttf         # font for all UI text
Routes.txt        # graph data: ports and weighted connections
PortCharges.txt   # port fee data used in route cost calculations
```

---

## Notes

Third semester Data Structures project. The constraint was no STL containers, so everything from the priority queue to the hash map is written by hand. The A* heuristic uses geographic coordinates for distance estimation. The UI is built entirely with raw SFML shapes and text — no UI library.

---

## License

Feel free to use or learn from this. Credit appreciated but not required.
