#pragma once
struct Bounce { bool edge = false; Bounce(int, int) {} bool update() { return edge; } bool fallingEdge() { bool e = edge; edge = false; return e; } };
