#include "algorithms.h"
#include "traffic.h"

#define INF 1000000.0f

/* =========================================================
   COMMON ROUTING FUNCTIONS
   ========================================================= */

static int allowed(int r,int pref)
{
    if(pref==MAIN_ONLY && roads[r].type!=0)
        return 0;

    return 1;
}

float route_cost(int r,int p,int pref)
{
    if(!allowed(r,pref))
        return INF;

    float load=congestion(r);
    float penalty=0;

    if(pref==AVOID_LOCAL && roads[r].type==2)
        penalty+=25;

    if(roads[r].incident)
        penalty+=30;

    if(p==DISTANCE)
        return roads[r].distance+penalty;

    if(p==TIME)
        return roads[r].time+
               roads[r].signal_delay+
               load*5+penalty;

    if(p==TRAFFIC)
        return load*20+
               roads[r].time*.3f+penalty;

    if(p==SIGNAL)
        return roads[r].signal_delay*4+
               roads[r].time+penalty;

    if(p==CAPACITY)
        return 100.0f/(available_capacity(r)+1)+
               roads[r].time+penalty;

    return roads[r].distance+
           roads[r].time+
           roads[r].signal_delay+
           load*8+penalty;
}

static RouteResult build(int s,int e,int parent[],float cost)
{
    RouteResult x={{0},0,cost,0,0,0,0,9999};

    int reverse[30];
    int n=0;

    if(s!=e && parent[e]<0)
        return x;

    for(int v=e;v!=-1 && n<30;v=parent[v])
    {
        reverse[n++]=v;

        if(v==s)
            break;
    }

    if(!n || reverse[n-1]!=s)
    {
        x.count=0;
        return x;
    }

    for(int i=n-1;i>=0;i--)
        x.path[x.count++]=reverse[i];

    float load=0;

    for(int i=0;i<x.count-1;i++)
    {
        int r=road_index(
            x.path[i],
            x.path[i+1]);

        if(r>=0)
        {
            x.distance+=roads[r].distance;

            x.time+=roads[r].time+
                    roads[r].signal_delay+
                    congestion(r)*5;

            load+=congestion(r);

            x.signals++;

            if(available_capacity(r)<x.min_capacity)
                x.min_capacity=available_capacity(r);
        }
    }

    if(x.count>1)
        x.avg_load=load/(x.count-1);

    if(x.min_capacity==9999)
        x.min_capacity=0;

    return x;
}

/* =========================================================
   DIJKSTRA
   ========================================================= */

RouteResult dijkstra(int s,int e,int p,int pref)
{
    float d[MAX_JUNCTIONS];
    int used[MAX_JUNCTIONS]={0};
    int parent[MAX_JUNCTIONS];

    for(int i=0;i<MAX_JUNCTIONS;i++)
    {
        d[i]=INF;
        parent[i]=-1;
    }

    d[s]=0;

    for(int k=0;k<MAX_JUNCTIONS;k++)
    {
        int u=-1;
        float best=INF;

        for(int i=0;i<MAX_JUNCTIONS;i++)
            if(!used[i] && d[i]<best)
            {
                best=d[i];
                u=i;
            }

        if(u<0)
            break;

        used[u]=1;

        for(int r=0;r<MAX_ROADS;r++)
        {
            int v=-1;

            if(roads[r].from==u)
                v=roads[r].to;

            else if(roads[r].to==u)
                v=roads[r].from;

            if(v<0)
                continue;

            float c=route_cost(r,p,pref);

            if(d[u]+c<d[v])
            {
                d[v]=d[u]+c;
                parent[v]=u;
            }
        }
    }

    return build(s,e,parent,d[e]);
}

/* =========================================================
   BELLMAN FORD
   ========================================================= */

RouteResult bellman_ford(int s,int e,int p,int pref)
{
    float d[MAX_JUNCTIONS];
    int parent[MAX_JUNCTIONS];

    for(int i=0;i<MAX_JUNCTIONS;i++)
    {
        d[i]=INF;
        parent[i]=-1;
    }

    d[s]=0;

    for(int k=1;k<MAX_JUNCTIONS;k++)
    {
        for(int r=0;r<MAX_ROADS;r++)
        {
            float c=route_cost(r,p,pref);

            if(c>=INF)
                continue;

            int a=roads[r].from;
            int b=roads[r].to;

            if(d[a]<INF && d[a]+c<d[b])
            {
                d[b]=d[a]+c;
                parent[b]=a;
            }

            if(d[b]<INF && d[b]+c<d[a])
            {
                d[a]=d[b]+c;
                parent[a]=b;
            }
        }
    }

    return build(s,e,parent,d[e]);
}

/* =========================================================
   BFS
   ========================================================= */

RouteResult bfs_route(int s,int e,int pref)
{
    int queue[30];
    int front=0,rear=0;

    int visited[MAX_JUNCTIONS]={0};
    int parent[MAX_JUNCTIONS];

    for(int i=0;i<MAX_JUNCTIONS;i++)
        parent[i]=-1;

    queue[rear++]=s;
    visited[s]=1;

    while(front<rear)
    {
        int u=queue[front++];

        if(u==e)
            break;

        for(int r=0;r<MAX_ROADS;r++)
        {
            if(!allowed(r,pref))
                continue;

            int v=-1;

            if(roads[r].from==u)
                v=roads[r].to;

            else if(roads[r].to==u)
                v=roads[r].from;

            if(v>=0 && !visited[v])
            {
                visited[v]=1;
                parent[v]=u;
                queue[rear++]=v;
            }
        }
    }

    return build(s,e,parent,0);
}

/* =========================================================
   DFS
   ========================================================= */

static int dfs_visit(
    int u,int e,int pref,
    int visited[],
    int parent[])
{
    visited[u]=1;

    if(u==e)
        return 1;

    for(int r=0;r<MAX_ROADS;r++)
    {
        if(!allowed(r,pref))
            continue;

        int v=-1;

        if(roads[r].from==u)
            v=roads[r].to;

        else if(roads[r].to==u)
            v=roads[r].from;

        if(v>=0 && !visited[v])
        {
            parent[v]=u;

            if(dfs_visit(v,e,pref,visited,parent))
                return 1;
        }
    }

    return 0;
}

RouteResult dfs_route(int s,int e,int pref)
{
    int visited[MAX_JUNCTIONS]={0};
    int parent[MAX_JUNCTIONS];

    for(int i=0;i<MAX_JUNCTIONS;i++)
        parent[i]=-1;

    dfs_visit(
        s,e,pref,
        visited,parent);

    return build(s,e,parent,0);
}

/* =========================================================
   FLOYD WARSHALL
   ========================================================= */

RouteResult floyd_route(int s,int e,int p,int pref)
{
    float d[MAX_JUNCTIONS][MAX_JUNCTIONS];
    int next[MAX_JUNCTIONS][MAX_JUNCTIONS];

    for(int i=0;i<MAX_JUNCTIONS;i++)
        for(int j=0;j<MAX_JUNCTIONS;j++)
        {
            d[i][j]=(i==j)?0:INF;
            next[i][j]=-1;
        }

    for(int r=0;r<MAX_ROADS;r++)
    {
        float c=route_cost(r,p,pref);

        if(c>=INF)
            continue;

        int a=roads[r].from;
        int b=roads[r].to;

        d[a][b]=d[b][a]=c;

        next[a][b]=b;
        next[b][a]=a;
    }

    for(int k=0;k<MAX_JUNCTIONS;k++)
        for(int i=0;i<MAX_JUNCTIONS;i++)
            for(int j=0;j<MAX_JUNCTIONS;j++)
                if(d[i][k]+d[k][j]<d[i][j])
                {
                    d[i][j]=
                        d[i][k]+d[k][j];

                    next[i][j]=
                        next[i][k];
                }

    RouteResult x=
        {{0},0,d[s][e],0,0,0,0,9999};

    if(next[s][e]<0)
        return x;

    int u=s;

    x.path[x.count++]=u;

    while(u!=e && x.count<30)
    {
        u=next[u][e];
        x.path[x.count++]=u;
    }

    float load=0;

    for(int i=0;i<x.count-1;i++)
    {
        int r=road_index(
            x.path[i],
            x.path[i+1]);

        x.distance+=roads[r].distance;

        x.time+=roads[r].time+
                roads[r].signal_delay+
                congestion(r)*5;

        load+=congestion(r);
        x.signals++;

        if(available_capacity(r)<x.min_capacity)
            x.min_capacity=
                available_capacity(r);
    }

    if(x.count>1)
        x.avg_load=
            load/(x.count-1);

    if(x.min_capacity==9999)
        x.min_capacity=0;

    return x;
}

/* =========================================================
   FORD FULKERSON
   ========================================================= */

int ford_fulkerson(int source,int destination)
{
    int residual[MAX_JUNCTIONS][MAX_JUNCTIONS]={0};

    for(int r=0;r<MAX_ROADS;r++)
    {
        int a=roads[r].from;
        int b=roads[r].to;

        int free=
            available_capacity(r);

        residual[a][b]+=free;
        residual[b][a]+=free;
    }

    int max_flow=0;

    while(1)
    {
        int queue[30];
        int front=0,rear=0;

        int visited[MAX_JUNCTIONS]={0};
        int parent[MAX_JUNCTIONS];

        queue[rear++]=source;
        visited[source]=1;
        parent[source]=-1;

        while(front<rear)
        {
            int u=queue[front++];

            for(int v=0;v<MAX_JUNCTIONS;v++)
            {
                if(!visited[v] &&
                   residual[u][v]>0)
                {
                    visited[v]=1;
                    parent[v]=u;
                    queue[rear++]=v;
                }
            }
        }

        if(!visited[destination])
            break;

        int flow=1000000;

        for(int v=destination;
            v!=source;
            v=parent[v])
        {
            int u=parent[v];

            if(residual[u][v]<flow)
                flow=residual[u][v];
        }

        for(int v=destination;
            v!=source;
            v=parent[v])
        {
            int u=parent[v];

            residual[u][v]-=flow;
            residual[v][u]+=flow;
        }

        max_flow+=flow;
    }

    return max_flow;
}

/* =========================================================
   PRIM
   ========================================================= */

float prim_mst(void)
{
    float key[MAX_JUNCTIONS];
    int used[MAX_JUNCTIONS]={0};

    for(int i=0;i<MAX_JUNCTIONS;i++)
        key[i]=INF;

    key[0]=0;

    float total=0;

    for(int count=0;
        count<MAX_JUNCTIONS;
        count++)
    {
        int u=-1;
        float best=INF;

        for(int i=0;i<MAX_JUNCTIONS;i++)
            if(!used[i] &&
               key[i]<best)
            {
                best=key[i];
                u=i;
            }

        if(u<0)
            break;

        used[u]=1;
        total+=key[u];

        for(int r=0;r<MAX_ROADS;r++)
        {
            int v=-1;

            if(roads[r].from==u)
                v=roads[r].to;

            else if(roads[r].to==u)
                v=roads[r].from;

            if(v>=0 &&
               !used[v] &&
               roads[r].distance<key[v])
            {
                key[v]=roads[r].distance;
            }
        }
    }

    return total;
}

/* =========================================================
   KRUSKAL
   ========================================================= */

static int find_set(int parent[],int x)
{
    if(parent[x]!=x)
        parent[x]=
            find_set(parent,parent[x]);

    return parent[x];
}

static void union_set(
    int parent[],
    int rank[],
    int a,int b)
{
    a=find_set(parent,a);
    b=find_set(parent,b);

    if(a==b)
        return;

    if(rank[a]<rank[b])
        parent[a]=b;

    else if(rank[a]>rank[b])
        parent[b]=a;

    else
    {
        parent[b]=a;
        rank[a]++;
    }
}

float kruskal_mst(void)
{
    int order[MAX_ROADS];

    for(int i=0;i<MAX_ROADS;i++)
        order[i]=i;

    for(int i=0;i<MAX_ROADS-1;i++)
        for(int j=i+1;j<MAX_ROADS;j++)
            if(roads[order[j]].distance <
               roads[order[i]].distance)
            {
                int temp=order[i];
                order[i]=order[j];
                order[j]=temp;
            }

    int parent[MAX_JUNCTIONS];
    int rank[MAX_JUNCTIONS]={0};

    for(int i=0;i<MAX_JUNCTIONS;i++)
        parent[i]=i;

    float total=0;
    int edges=0;

    for(int i=0;
        i<MAX_ROADS &&
        edges<MAX_JUNCTIONS-1;
        i++)
    {
        int r=order[i];

        int a=roads[r].from;
        int b=roads[r].to;

        if(find_set(parent,a)!=
           find_set(parent,b))
        {
            union_set(
                parent,rank,a,b);

            total+=roads[r].distance;
            edges++;
        }
    }

    return total;
}

/* =========================================================
   MERGE SORT
   Used to sort traffic workloads.
   ========================================================= */

static void merge(
    int a[],
    int left,
    int mid,
    int right)
{
    int temp[100];
    int i=left;
    int j=mid+1;
    int k=0;

    while(i<=mid && j<=right)
    {
        if(a[i]<=a[j])
            temp[k++]=a[i++];

        else
            temp[k++]=a[j++];
    }

    while(i<=mid)
        temp[k++]=a[i++];

    while(j<=right)
        temp[k++]=a[j++];

    for(i=0;i<k;i++)
        a[left+i]=temp[i];
}

void merge_sort(
    int a[],
    int left,
    int right)
{
    if(left>=right)
        return;

    int mid=
        (left+right)/2;

    merge_sort(
        a,left,mid);

    merge_sort(
        a,mid+1,right);

    merge(
        a,left,mid,right);
}

/* =========================================================
   QUICK SORT
   ========================================================= */

static int partition(
    int a[],
    int low,
    int high)
{
    int pivot=a[high];
    int i=low-1;

    for(int j=low;j<high;j++)
    {
        if(a[j]<=pivot)
        {
            i++;

            int temp=a[i];
            a[i]=a[j];
            a[j]=temp;
        }
    }

    int temp=a[i+1];
    a[i+1]=a[high];
    a[high]=temp;

    return i+1;
}

void quick_sort(
    int a[],
    int low,
    int high)
{
    if(low<high)
    {
        int p=
            partition(a,low,high);

        quick_sort(
            a,low,p-1);

        quick_sort(
            a,p+1,high);
    }
}

/* =========================================================
   ITERATIVE BINARY SEARCH
   ========================================================= */

int binary_search_iterative(
    int a[],
    int n,
    int key)
{
    int left=0;
    int right=n-1;

    while(left<=right)
    {
        int mid=
            (left+right)/2;

        if(a[mid]==key)
            return mid;

        if(a[mid]<key)
            left=mid+1;

        else
            right=mid-1;
    }

    return -1;
}

/* =========================================================
   RECURSIVE BINARY SEARCH
   ========================================================= */

int binary_search_recursive(
    int a[],
    int left,
    int right,
    int key)
{
    if(left>right)
        return -1;

    int mid=
        (left+right)/2;

    if(a[mid]==key)
        return mid;

    if(a[mid]>key)
        return binary_search_recursive(
            a,left,mid-1,key);

    return binary_search_recursive(
        a,mid+1,right,key);
}

/* =========================================================
   MAXIMUM SUBARRAY
   Finds strongest continuous traffic-growth period.
   ========================================================= */

static int max_crossing(
    int a[],
    int left,
    int mid,
    int right)
{
    int sum=0;
    int left_sum=-1000000;

    for(int i=mid;i>=left;i--)
    {
        sum+=a[i];

        if(sum>left_sum)
            left_sum=sum;
    }

    sum=0;

    int right_sum=-1000000;

    for(int i=mid+1;i<=right;i++)
    {
        sum+=a[i];

        if(sum>right_sum)
            right_sum=sum;
    }

    return left_sum+right_sum;
}

static int max_sub(
    int a[],
    int left,
    int right)
{
    if(left==right)
        return a[left];

    int mid=
        (left+right)/2;

    int x=
        max_sub(a,left,mid);

    int y=
        max_sub(a,mid+1,right);

    int z=
        max_crossing(
            a,left,mid,right);

    int best=
        x>y ? x:y;

    return best>z ? best:z;
}

int maximum_subarray(
    int a[],
    int n)
{
    if(n<=0)
        return 0;

    return max_sub(
        a,0,n-1);
}

/* =========================================================
   FAST POWER
   ========================================================= */

long long fast_power(
    long long base,
    int power)
{
    if(power==0)
        return 1;

    long long half=
        fast_power(
            base,power/2);

    if(power%2==0)
        return half*half;

    return base*half*half;
}

/* =========================================================
   CELEBRITY PROBLEM
   Demonstration of elimination technique.
   ========================================================= */

int celebrity_problem(
    int matrix[][6],
    int n)
{
    int candidate=0;

    for(int i=1;i<n;i++)
    {
        if(matrix[candidate][i])
            candidate=i;
    }

    for(int i=0;i<n;i++)
    {
        if(i==candidate)
            continue;

        if(matrix[candidate][i] ||
           !matrix[i][candidate])
            return -1;
    }

    return candidate;
}

/* =========================================================
   ACTIVITY SELECTION
   Returns number of non-overlapping activities.
   Activities must be sorted by finish time.
   ========================================================= */

int activity_selection(
    int start[],
    int finish[],
    int n)
{
    if(n<=0)
        return 0;

    int count=1;
    int last=0;

    for(int i=1;i<n;i++)
    {
        if(start[i]>=finish[last])
        {
            count++;
            last=i;
        }
    }

    return count;
}