#ifndef TRAFFIC_H
#define TRAFFIC_H

#define MAX_JUNCTIONS 15
#define MAX_ROADS 25

typedef struct {
    int id;
    char name[40];
    int vehicles, green_time, x, y, signal;
} Junction;

typedef struct {
    int from, to;
    float distance;
    int time, vehicles, capacity;
    int signal_delay, incident, type;
} Road;

extern Junction junctions[MAX_JUNCTIONS];
extern Road roads[MAX_ROADS];

void initialize_traffic(void);
float congestion(int r);
int available_capacity(int r);
int calculate_green_time(int vehicles);
int road_index(int a, int b);

#endif