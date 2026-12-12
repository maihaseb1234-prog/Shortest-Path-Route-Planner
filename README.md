SHORTEST PATH & ROUTE PLANNER SYSTEM
====================================

Course   : Data Structures
Doctor   : Dr. Shaimaa
Language : C++ (Qt 6)


TEAM MEMBERS
------------
1. Mai Abdelhaseb Abdelwahab      ID: 25030208      Group 10
2. Yasmin Abdelrahman Metwali     ID: 25030257      Group 10
3. Heba Mohamed Rezk              ID: 25030400      Group 11
4. Mona Mohamed Elsayed           ID: 25030341      Group 11
5. Mariam Haitham Mohamed         ID: 25030116      Group 11
6. Rawnaa Elsayed Muslim          ID: 25030117      Group 1


ABOUT THE PROJECT
-----------------
A desktop application that finds the shortest or fastest route
between places in Egypt on an interactive map. It uses three
algorithms: Dijkstra, A* and Bellman-Ford, and compares them.

Main features:
- Find the route by shortest distance or fastest time
- Animated search and a moving car on the final route
- Compare Algorithms, Benchmark and Self-Test buttons
- Add / delete / close roads and add new places
- Save and load maps, light and dark themes


HOW TO RUN
----------
Requirements: Qt 6.5 or newer, CMake 3.19 or newer, Qt Creator.

1. Open Qt Creator.
2. Choose File > Open File or Project, and select CMakeLists.txt.
3. Choose a Qt 6 kit (for example Desktop Qt 6 MinGW 64-bit)
   and click Configure Project.
4. Click the green Run button (or press Ctrl + R).

The data file (egypt_places.csv) is already embedded in the program.


HOW TO USE
----------
1. Choose the start place in "From" and the destination in "To".
2. Choose "Shortest distance" or "Fastest time".
3. Click "Find Shortest Path".
4. Click "Compare Algorithms" to compare the three algorithms.
5. Click "Run Self-Test" to run the automatic tests.
