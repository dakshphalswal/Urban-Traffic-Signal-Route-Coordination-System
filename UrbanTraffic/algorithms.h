#ifndef ALGORITHMS_H
#define ALGORITHMS_H

#define DISTANCE 0
#define TIME 1
#define TRAFFIC 2
#define SIGNAL 3
#define CAPACITY 4
#define BALANCED 5

#define ALLOW_ALL 0
#define AVOID_LOCAL 1
#define MAIN_ONLY 2

typedef struct {
    int path[30], count;
    float cost, distance, time, avg_load;
    int signals, min_capacity;
} RouteResult;

/* ROUTING */
RouteResult dijkstra(int,int,int,int);
RouteResult bellman_ford(int,int,int,int);
RouteResult floyd_route(int,int,int,int);
RouteResult bfs_route(int,int,int);
RouteResult dfs_route(int,int,int);
float route_cost(int,int,int);

/* GRAPH */
int ford_fulkerson(int,int);
float prim_mst(void);
float kruskal_mst(void);

/* SORTING */
void merge_sort(int a[],int left,int right);
void quick_sort(int a[],int low,int high);

/* SEARCHING */
int binary_search_iterative(int a[],int n,int key);
int binary_search_recursive(int a[],int left,int right,int key);

/* DIVIDE AND CONQUER */
int maximum_subarray(int a[],int n);
long long fast_power(long long base,int power);
int celebrity_problem(int matrix[][6],int n);

/* GREEDY */
int activity_selection(int start[],int finish[],int n);

#endif