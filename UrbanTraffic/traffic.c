#include "traffic.h"

Junction junctions[MAX_JUNCTIONS] = {
    {0,"UPES Gate",32,30,80,100,2},
    {1,"Bidholi",40,30,180,130,2},
    {2,"Pondha",48,30,280,100,0},
    {3,"Kandoli",30,30,270,200,2},
    {4,"Prem Nagar",65,40,400,170,0},
    {5,"Nanda Ki Chowki",72,55,500,220,2},
    {6,"Ballupur",80,55,610,180,0},
    {7,"Vasant Vihar",52,40,590,300,2},
    {8,"Clock Tower",90,55,760,110,0},
    {9,"Centrio Mall",58,40,720,220,2},
    {10,"ISBT",88,55,760,360,0},
    {11,"Mall of Dehradun",45,30,900,330,2},
    {12,"Rajpur Road",75,55,850,150,0},
    {13,"Local Junction A",22,20,360,300,2},
    {14,"Local Junction B",28,20,480,350,0}
};

/* Road type:
   0 = Main Road
   1 = Secondary Road
   2 = Local Road / Gali
*/

Road roads[MAX_ROADS] = {
    {0,1,2.0,4,25,55,1,0,1},
    {0,2,3.8,7,32,60,2,0,0},
    {1,2,2.1,5,38,60,1,0,1},
    {1,3,2.5,5,20,40,1,0,2},
    {2,3,2.0,4,25,45,1,0,1},

    {2,4,4.2,8,50,70,3,0,0},
    {3,4,3.5,7,30,55,2,0,1},
    {3,13,2.8,5,15,30,1,0,2},
    {13,4,2.5,5,18,35,1,0,2},
    {13,14,3.0,6,20,35,1,0,2},

    {4,5,3.0,6,60,75,3,0,0},
    {4,6,5.0,9,52,75,3,0,0},
    {5,6,3.5,7,68,85,4,0,0},
    {5,7,4.0,8,45,70,2,0,1},
    {14,7,3.0,6,22,40,1,0,2},

    {6,8,4.5,9,75,90,4,0,0},
    {6,9,3.5,7,55,80,3,0,0},
    {7,9,3.0,6,42,70,2,0,1},
    {7,10,4.5,8,58,85,3,0,0},
    {9,8,2.5,5,62,80,3,0,0},

    {9,10,4.0,7,55,85,2,0,0},
    {8,12,3.0,6,70,90,3,0,0},
    {12,11,6.0,10,48,80,2,0,0},
    {10,11,5.0,9,45,80,2,0,0},
    {9,11,6.5,10,40,75,2,0,1}
};

int calculate_green_time(int v)
{
    if(v < 30) return 20;
    if(v < 50) return 30;
    if(v < 70) return 40;
    return 55;
}

void initialize_traffic(void)
{
    for(int i=0; i<MAX_JUNCTIONS; i++)
        junctions[i].green_time =
            calculate_green_time(junctions[i].vehicles);
}

float congestion(int r)
{
    if(roads[r].capacity == 0)
        return 0;

    return (float)roads[r].vehicles / roads[r].capacity;
}

int available_capacity(int r)
{
    int available =
        roads[r].capacity - roads[r].vehicles;

    return available > 0 ? available : 0;
}

int road_index(int a, int b)
{
    for(int r=0; r<MAX_ROADS; r++)
        if((roads[r].from==a && roads[r].to==b) ||
           (roads[r].from==b && roads[r].to==a))
            return r;

    return -1;
}