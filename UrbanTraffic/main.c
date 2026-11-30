#include <gtk/gtk.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "traffic.h"
#include "algorithms.h"

GtkWidget *content,*from_box,*to_box,*priority_box,*road_box;
GtkWidget *result_box,*map_area,*cap_from,*cap_to,*cap_input,*cap_result;
GtkWidget *e_type,*e_from,*e_to,*e_result,*e_map;

RouteResult routes[5],current_route,emergency_route;
int route_ready=0,emergency_active=0,old_signals[MAX_JUNCTIONS];

const char *places[]={
 "UPES Gate","Bidholi","Pondha","Kandoli","Prem Nagar",
 "Nanda Ki Chowki","Ballupur","Vasant Vihar","Clock Tower",
 "Centrio Mall","ISBT","Mall of Dehradun","Rajpur Road",
 "Local Junction A","Local Junction B",NULL
};

void load_css(){
 GtkCssProvider *c=gtk_css_provider_new();
 gtk_css_provider_load_from_path(c,"style.css");
 gtk_style_context_add_provider_for_display(gdk_display_get_default(),
  GTK_STYLE_PROVIDER(c),GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
 g_object_unref(c);
}

GtkWidget *txt(const char *s,const char *style){
 GtkWidget *l=gtk_label_new(s);
 gtk_label_set_xalign(GTK_LABEL(l),0);
 gtk_label_set_wrap(GTK_LABEL(l),TRUE);
 if(style) gtk_widget_add_css_class(l,style);
 return l;
}

void clear_page(){
 GtkWidget *x;
 while((x=gtk_widget_get_first_child(content)))
  gtk_box_remove(GTK_BOX(content),x);
}

int has_road(RouteResult *r,int a,int b){
 for(int i=0;i<r->count-1;i++)
  if((r->path[i]==a&&r->path[i+1]==b)||
     (r->path[i]==b&&r->path[i+1]==a)) return 1;
 return 0;
}

/* ================= MAP ================= */

void draw_network(cairo_t *cr,int w,int h,RouteResult *route,int active){
 double sx=w/1000.0,sy=h/470.0;
 cairo_set_source_rgb(cr,.96,.98,1); cairo_paint(cr);

 for(int r=0;r<MAX_ROADS;r++){
  Junction a=junctions[roads[r].from],b=junctions[roads[r].to];
  float load=congestion(r);

  if(active&&has_road(route,a.id,b.id)){
   cairo_set_source_rgb(cr,.08,.40,.92); cairo_set_line_width(cr,7);
  }else if(load>=.85){
   cairo_set_source_rgb(cr,.9,.18,.18); cairo_set_line_width(cr,4);
  }else if(load>=.60){
   cairo_set_source_rgb(cr,.95,.60,.10); cairo_set_line_width(cr,4);
  }else{
   cairo_set_source_rgb(cr,.25,.70,.40); cairo_set_line_width(cr,4);
  }

  if(roads[r].type==2){
   double dash[]={5,4};
   cairo_set_dash(cr,dash,2,0);
  }else cairo_set_dash(cr,NULL,0,0);

  cairo_move_to(cr,a.x*sx,a.y*sy);
  cairo_line_to(cr,b.x*sx,b.y*sy);
  cairo_stroke(cr);
  cairo_set_dash(cr,NULL,0,0);
 }

 for(int i=0;i<MAX_JUNCTIONS;i++){
  double x=junctions[i].x*sx,y=junctions[i].y*sy;

  cairo_set_source_rgb(cr,1,1,1);
  cairo_arc(cr,x,y,10,0,6.28); cairo_fill_preserve(cr);
  cairo_set_source_rgb(cr,.15,.25,.35); cairo_set_line_width(cr,2); cairo_stroke(cr);

  if(junctions[i].signal==0) cairo_set_source_rgb(cr,.9,.1,.1);
  else if(junctions[i].signal==1) cairo_set_source_rgb(cr,.95,.7,.05);
  else cairo_set_source_rgb(cr,.1,.75,.3);

  cairo_arc(cr,x+15,y-15,6,0,6.28); cairo_fill(cr);

  cairo_set_source_rgb(cr,.1,.15,.22);
  cairo_select_font_face(cr,"Sans",CAIRO_FONT_SLANT_NORMAL,CAIRO_FONT_WEIGHT_BOLD);
  cairo_set_font_size(cr,11);
  cairo_move_to(cr,x+13,y+18);
  cairo_show_text(cr,junctions[i].name);
 }
}

void draw_map(GtkDrawingArea *a,cairo_t *cr,int w,int h,gpointer d){
 draw_network(cr,w,h,&current_route,route_ready);
}

void draw_emergency(GtkDrawingArea *a,cairo_t *cr,int w,int h,gpointer d){
 draw_network(cr,w,h,&emergency_route,emergency_active);
}

/* ================= ROUTING ================= */

void route_card(const char *name,RouteResult r,
                const char *tc,const char *sc,const char *note,double runtime){
 char out[1500]="",t[300];

 sprintf(out,"%s\n",name);

 if(!r.count){
  strcat(out,"No valid route.");
  gtk_box_append(GTK_BOX(result_box),txt(out,"algo-card"));
  return;
 }

 strcat(out,"Route: ");
 for(int i=0;i<r.count;i++){
  strcat(out,junctions[r.path[i]].name);
  if(i<r.count-1) strcat(out," -> ");
 }

 sprintf(t,"\nDistance: %.1f km | ETA: %.1f min | Traffic: %.0f%% | Signals: %d | Spare Capacity: %d",
  r.distance,r.time,r.avg_load*100,r.signals,r.min_capacity);
 strcat(out,t);

 sprintf(t,"\nRuntime: %.3f ms | Time: %s | Space: %s\n%s",
  runtime,tc,sc,note);
 strcat(out,t);

 gtk_box_append(GTK_BOX(result_box),txt(out,"algo-card"));
}

void compare_routes(GtkButton *b,gpointer d){
 int s=gtk_drop_down_get_selected(GTK_DROP_DOWN(from_box));
 int e=gtk_drop_down_get_selected(GTK_DROP_DOWN(to_box));
 int p=gtk_drop_down_get_selected(GTK_DROP_DOWN(priority_box));
 int pref=gtk_drop_down_get_selected(GTK_DROP_DOWN(road_box));

 if(s==e) return;

 GtkWidget *x;
 while((x=gtk_widget_get_first_child(result_box)))
  gtk_box_remove(GTK_BOX(result_box),x);

 clock_t a,z;
 double runtime[5];

 a=clock(); routes[0]=dijkstra(s,e,p,pref); z=clock();
 runtime[0]=(double)(z-a)*1000/CLOCKS_PER_SEC;

 a=clock(); routes[1]=bellman_ford(s,e,p,pref); z=clock();
 runtime[1]=(double)(z-a)*1000/CLOCKS_PER_SEC;

 a=clock(); routes[2]=floyd_route(s,e,p,pref); z=clock();
 runtime[2]=(double)(z-a)*1000/CLOCKS_PER_SEC;

 a=clock(); routes[3]=bfs_route(s,e,pref); z=clock();
 runtime[3]=(double)(z-a)*1000/CLOCKS_PER_SEC;

 a=clock(); routes[4]=dfs_route(s,e,pref); z=clock();
 runtime[4]=(double)(z-a)*1000/CLOCKS_PER_SEC;

 current_route=routes[0];
 route_ready=current_route.count>0;
 gtk_widget_queue_draw(map_area);

 gtk_box_append(GTK_BOX(result_box),txt("ALGORITHM COMPARISON","section-title"));

 route_card("Dijkstra (Greedy)",routes[0],"O(V²)","O(V)",
  "Weighted optimal route for selected priority.",runtime[0]);

 route_card("Bellman-Ford",routes[1],"O(VE)","O(V)",
  "Weighted shortest-path comparison.",runtime[1]);

 route_card("Floyd-Warshall",routes[2],"O(V³)","O(V²)",
  "All-pairs shortest paths.",runtime[2]);

 route_card("BFS",routes[3],"O(V+E)","O(V)",
  "Minimum number of road hops.",runtime[3]);

 route_card("DFS",routes[4],"O(V+E)","O(V)",
  "Graph exploration route; not guaranteed optimal.",runtime[4]);
}

/* ================= CAPACITY ALLOCATION ================= */

void calculate_flow(GtkButton *b,gpointer d){
 int s=gtk_drop_down_get_selected(GTK_DROP_DOWN(cap_from));
 int e=gtk_drop_down_get_selected(GTK_DROP_DOWN(cap_to));
 int requested=atoi(gtk_editable_get_text(GTK_EDITABLE(cap_input)));

 if(s==e || requested<=0){
  gtk_label_set_text(GTK_LABEL(cap_result),"Enter valid locations and vehicle count.");
  return;
 }

 int maxflow=ford_fulkerson(s,e);
 int accepted=requested<maxflow?requested:maxflow;
 int redirected=requested-accepted;

 char out[700];

 sprintf(out,
  "FORD-FULKERSON CAPACITY ALLOCATION\n\n"
  "Requested Vehicles: %d\n"
  "Maximum Available Network Flow: %d vehicles\n"
  "Vehicles Accepted Now: %d\n"
  "Vehicles Requiring Alternate Route / Waiting: %d\n\n"
  "Time Complexity: O(E × MaxFlow)\n"
  "Purpose: Prevents road-capacity overload.",
  requested,maxflow,accepted,redirected);

 gtk_label_set_text(GTK_LABEL(cap_result),out);
}

/* ================= PAGES ================= */

void dashboard(){
 gtk_box_append(GTK_BOX(content),txt("Traffic Control Dashboard","title"));
 gtk_box_append(GTK_BOX(content),txt("Urban Traffic Signal & Route Coordination System","subtitle"));
 gtk_box_append(GTK_BOX(content),txt("15 Junctions • 25 Roads • Adaptive Signals • Emergency Priority","feature"));
 gtk_box_append(GTK_BOX(content),txt("5 Route Algorithms • Ford-Fulkerson • Prim • Kruskal","feature"));
}

void route_page(){
 const char *p[]={"Shortest Distance","Fastest Time","Least Traffic",
  "Minimum Signal Delay","Maximum Road Capacity","Balanced",NULL};

 const char *rp[]={"Allow All Roads","Avoid Local Roads / Gali","Main Roads Only",NULL};

 GtkWidget *form=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,8);
 GtkWidget *button=gtk_button_new_with_label("Compare Routes");

 from_box=gtk_drop_down_new_from_strings(places);
 to_box=gtk_drop_down_new_from_strings(places);
 priority_box=gtk_drop_down_new_from_strings(p);
 road_box=gtk_drop_down_new_from_strings(rp);

 gtk_drop_down_set_selected(GTK_DROP_DOWN(to_box),8);
 gtk_drop_down_set_selected(GTK_DROP_DOWN(priority_box),1);

 gtk_box_append(GTK_BOX(content),txt("Smart Route Planner","title"));
 gtk_box_append(GTK_BOX(content),txt("Compare routing algorithms using traffic, signals, capacity and road preferences.","subtitle"));

 gtk_box_append(GTK_BOX(form),from_box);
 gtk_box_append(GTK_BOX(form),to_box);
 gtk_box_append(GTK_BOX(form),priority_box);
 gtk_box_append(GTK_BOX(form),road_box);
 gtk_box_append(GTK_BOX(form),button);
 gtk_box_append(GTK_BOX(content),form);

 map_area=gtk_drawing_area_new();
 gtk_widget_set_size_request(map_area,-1,470);
 gtk_widget_add_css_class(map_area,"map");
 gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(map_area),draw_map,NULL,NULL);
 gtk_box_append(GTK_BOX(content),map_area);

 gtk_box_append(GTK_BOX(content),txt(
  "Green = Low • Orange = Moderate • Red = Heavy • Dashed = Local/Gali • Blue = Dijkstra","feature"));

 result_box=gtk_box_new(GTK_ORIENTATION_VERTICAL,10);
 gtk_box_append(GTK_BOX(content),result_box);

 g_signal_connect(button,"clicked",G_CALLBACK(compare_routes),NULL);
}

void signal_page(){
 gtk_box_append(GTK_BOX(content),txt("Adaptive Traffic Signals","title"));
 gtk_box_append(GTK_BOX(content),txt("Vehicle density automatically changes green-light duration.","subtitle"));

 for(int i=0;i<MAX_JUNCTIONS;i++){
  char s[250];
  const char *state=junctions[i].signal==0?"RED":
                    junctions[i].signal==1?"YELLOW":"GREEN";

  sprintf(s,"%s | Vehicles: %d | Signal: %s | Green Time: %d sec",
   junctions[i].name,junctions[i].vehicles,state,junctions[i].green_time);

  GtkWidget *row=txt(s,"feature");
  gtk_widget_add_css_class(row,junctions[i].signal==2?"signal-green":"signal-red");
  gtk_box_append(GTK_BOX(content),row);
 }
}

void capacity_page(){
 gtk_box_append(GTK_BOX(content),txt("Road Capacity & Vehicle Allocation","title"));
 gtk_box_append(GTK_BOX(content),txt(
  "Monitor roads and use Ford-Fulkerson to calculate how many additional vehicles the network can accept.","subtitle"));

 GtkWidget *form=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,8);
 GtkWidget *button=gtk_button_new_with_label("Allocate Vehicles");

 cap_from=gtk_drop_down_new_from_strings(places);
 cap_to=gtk_drop_down_new_from_strings(places);
 cap_input=gtk_entry_new();

 gtk_entry_set_placeholder_text(GTK_ENTRY(cap_input),"Vehicles e.g. 100");
 gtk_drop_down_set_selected(GTK_DROP_DOWN(cap_to),8);

 gtk_box_append(GTK_BOX(form),cap_from);
 gtk_box_append(GTK_BOX(form),cap_to);
 gtk_box_append(GTK_BOX(form),cap_input);
 gtk_box_append(GTK_BOX(form),button);
 gtk_box_append(GTK_BOX(content),form);

 cap_result=txt("Enter a vehicle demand to test network capacity.","algo-card");
 gtk_box_append(GTK_BOX(content),cap_result);

 g_signal_connect(button,"clicked",G_CALLBACK(calculate_flow),NULL);

 gtk_box_append(GTK_BOX(content),txt("LIVE ROAD CAPACITY","section-title"));

 for(int r=0;r<MAX_ROADS;r++){
  char s[300];
  float load=congestion(r)*100;
  const char *type=roads[r].type==0?"Main":roads[r].type==1?"Secondary":"Local/Gali";

  sprintf(s,"%s -> %s | %s\nVehicles: %d/%d | Free: %d | Load: %.0f%%",
   junctions[roads[r].from].name,junctions[roads[r].to].name,type,
   roads[r].vehicles,roads[r].capacity,available_capacity(r),load);

  GtkWidget *row=txt(s,"feature");
  gtk_widget_add_css_class(row,load>=85?"capacity-high":
                               load>=60?"capacity-medium":"capacity-low");
  gtk_box_append(GTK_BOX(content),row);
 }
}

/* ================= EMERGENCY ================= */

void start_emergency(GtkButton *b,gpointer d){
 int type=gtk_drop_down_get_selected(GTK_DROP_DOWN(e_type));
 int s=gtk_drop_down_get_selected(GTK_DROP_DOWN(e_from));
 int e=gtk_drop_down_get_selected(GTK_DROP_DOWN(e_to));

 if(s==e) return;

 for(int i=0;i<MAX_JUNCTIONS;i++)
  old_signals[i]=junctions[i].signal;

 emergency_route=dijkstra(s,e,TIME,ALLOW_ALL);
 if(!emergency_route.count) return;

 emergency_active=1;

 for(int i=0;i<emergency_route.count;i++)
  junctions[emergency_route.path[i]].signal=2;

 const char *vehicle[]={"Ambulance","Fire Brigade","Police"};
 char out[1300]="",t[300];

 sprintf(out,"EMERGENCY GREEN CORRIDOR ACTIVE\nVehicle: %s\nRoute: ",vehicle[type]);

 for(int i=0;i<emergency_route.count;i++){
  strcat(out,junctions[emergency_route.path[i]].name);
  if(i<emergency_route.count-1) strcat(out," -> ");
 }

 sprintf(t,"\nDistance: %.1f km | ETA: %.1f min | Signals Overridden: %d\nAlgorithm: Dijkstra - Fastest Time",
  emergency_route.distance,emergency_route.time,emergency_route.count);

 strcat(out,t);
 gtk_label_set_text(GTK_LABEL(e_result),out);
 gtk_widget_queue_draw(e_map);
}

void clear_emergency(GtkButton *b,gpointer d){
 if(!emergency_active) return;

 for(int i=0;i<MAX_JUNCTIONS;i++)
  junctions[i].signal=old_signals[i];

 emergency_active=0;
 gtk_label_set_text(GTK_LABEL(e_result),"Emergency cleared. Normal adaptive signals restored.");
 gtk_widget_queue_draw(e_map);
}

void emergency_page(){
 const char *types[]={"Ambulance","Fire Brigade","Police",NULL};

 GtkWidget *form=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,8);
 GtkWidget *start=gtk_button_new_with_label("Activate Green Corridor");
 GtkWidget *clear=gtk_button_new_with_label("Emergency Cleared");

 e_type=gtk_drop_down_new_from_strings(types);
 e_from=gtk_drop_down_new_from_strings(places);
 e_to=gtk_drop_down_new_from_strings(places);
 gtk_drop_down_set_selected(GTK_DROP_DOWN(e_to),10);

 gtk_box_append(GTK_BOX(content),txt("Emergency Vehicle Priority","title"));
 gtk_box_append(GTK_BOX(content),txt("Emergency vehicles receive fastest-route and traffic-signal priority.","subtitle"));

 gtk_box_append(GTK_BOX(form),e_type);
 gtk_box_append(GTK_BOX(form),e_from);
 gtk_box_append(GTK_BOX(form),e_to);
 gtk_box_append(GTK_BOX(form),start);
 gtk_box_append(GTK_BOX(form),clear);
 gtk_box_append(GTK_BOX(content),form);

 e_map=gtk_drawing_area_new();
 gtk_widget_set_size_request(e_map,-1,470);
 gtk_widget_add_css_class(e_map,"map");
 gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(e_map),draw_emergency,NULL,NULL);
 gtk_box_append(GTK_BOX(content),e_map);

 e_result=txt("Select emergency vehicle, source and destination.","feature");
 gtk_box_append(GTK_BOX(content),e_result);

 g_signal_connect(start,"clicked",G_CALLBACK(start_emergency),NULL);
 g_signal_connect(clear,"clicked",G_CALLBACK(clear_emergency),NULL);
}

/* ================= DAA ================= */

void algo(const char *name,const char *use,const char *time,const char *space,const char *status){
 char s[650];
 sprintf(s,"%s\nUse: %s\nTime: %s | Space: %s | %s",name,use,time,space,status);
 gtk_box_append(GTK_BOX(content),txt(s,"algo-card"));
}

void algorithm_page(){
 gtk_box_append(GTK_BOX(content),txt("DAA Algorithms & Analysis","title"));

 gtk_box_append(GTK_BOX(content),txt("IMPLEMENTED","section-title"));

 algo("Dijkstra","Weighted traffic routing","O(V²)","O(V)","IMPLEMENTED");
 algo("Bellman-Ford","Alternative weighted routing","O(VE)","O(V)","IMPLEMENTED");
 algo("Floyd-Warshall","All-pairs routing","O(V³)","O(V²)","IMPLEMENTED");
 algo("BFS","Minimum-hop routing","O(V+E)","O(V)","IMPLEMENTED");
 algo("DFS","Graph exploration","O(V+E)","O(V)","IMPLEMENTED");
 algo("Ford-Fulkerson","Vehicle capacity allocation","O(E × MaxFlow)","O(V+E)","IMPLEMENTED");

 clock_t a=clock();
 float prim=prim_mst();
 clock_t b=clock();
 double pt=(double)(b-a)*1000/CLOCKS_PER_SEC;

 a=clock();
 float kruskal=kruskal_mst();
 b=clock();
 double kt=(double)(b-a)*1000/CLOCKS_PER_SEC;

 char mst[700];

 sprintf(mst,
  "PRIM vs KRUSKAL — ROAD INFRASTRUCTURE\n\n"
  "Prim MST Cost: %.1f km | Runtime: %.3f ms | Time: O(V²)\n"
  "Kruskal MST Cost: %.1f km | Runtime: %.3f ms | Time: O(E log E)\n\n"
  "Both find a Minimum Spanning Tree connecting all city junctions at minimum total road cost.",
  prim,pt,kruskal,kt);

 gtk_box_append(GTK_BOX(content),txt(mst,"algo-card"));

 gtk_box_append(GTK_BOX(content),txt("NEXT DAA MODULES","section-title"));

 algo("Merge Sort / Quick Sort","Traffic record sorting","O(n log n)","Varies","NEXT");
 algo("Binary Search","Traffic/junction searching","O(log n)","Varies","NEXT");
 algo("Knapsack / LCS / TSP","Dynamic programming","Varies","Varies","PLANNED");
 algo("Huffman","Traffic-event compression","O(n log n)","O(n)","PLANNED");
 algo("KMP / Rabin-Karp / Naive / FA","Incident matching","Varies","Varies","PLANNED");
 algo("N-Queens / Subset / Branch & Bound","Backtracking/exact decisions","Exponential","Varies","PLANNED");
 algo("Classical / Strassen","Matrix benchmark","O(n³) / O(n^2.807)","O(n²)","PLANNED");
}

/* ================= NAV ================= */

void page(GtkButton *b,gpointer data){
 clear_page();
 const char *name=data;

 if(!strcmp(name,"Dashboard")) dashboard();
 else if(!strcmp(name,"Route Planner")) route_page();
 else if(!strcmp(name,"Traffic Signals")) signal_page();
 else if(!strcmp(name,"Road Capacity")) capacity_page();
 else if(!strcmp(name,"Emergency Vehicles")) emergency_page();
 else algorithm_page();
}

GtkWidget *nav(const char *name){
 GtkWidget *b=gtk_button_new_with_label(name);
 gtk_widget_add_css_class(b,"nav-button");
 g_signal_connect(b,"clicked",G_CALLBACK(page),(gpointer)name);
 return b;
}

static void activate(GtkApplication *app,gpointer data){
 load_css();
 initialize_traffic();

 GtkWidget *window=gtk_application_window_new(app);
 GtkWidget *root=gtk_box_new(GTK_ORIENTATION_HORIZONTAL,0);
 GtkWidget *side=gtk_box_new(GTK_ORIENTATION_VERTICAL,10);
 GtkWidget *scroll=gtk_scrolled_window_new();

 gtk_window_set_title(GTK_WINDOW(window),"Urban Traffic Signal & Route Coordination System");
 gtk_window_set_default_size(GTK_WINDOW(window),1400,850);

 gtk_widget_add_css_class(side,"sidebar");
 gtk_widget_set_size_request(side,230,-1);

 gtk_box_append(GTK_BOX(side),txt("UrbanFlow","brand"));
 gtk_box_append(GTK_BOX(side),txt("DAA Traffic System","subtitle"));

 const char *items[]={"Dashboard","Route Planner","Traffic Signals",
                      "Road Capacity","Emergency Vehicles","DAA Algorithms"};

 for(int i=0;i<6;i++)
  gtk_box_append(GTK_BOX(side),nav(items[i]));

 content=gtk_box_new(GTK_ORIENTATION_VERTICAL,15);
 gtk_widget_add_css_class(content,"content");

 gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll),content);
 gtk_widget_set_hexpand(scroll,TRUE);
 gtk_widget_set_vexpand(scroll,TRUE);

 gtk_box_append(GTK_BOX(root),side);
 gtk_box_append(GTK_BOX(root),scroll);
 gtk_window_set_child(GTK_WINDOW(window),root);

 page(NULL,"Dashboard");
 gtk_window_present(GTK_WINDOW(window));
}

int main(int argc,char **argv){
 GtkApplication *app=gtk_application_new(
  "com.daa.urbantraffic",G_APPLICATION_DEFAULT_FLAGS);

 g_signal_connect(app,"activate",G_CALLBACK(activate),NULL);

 int status=g_application_run(G_APPLICATION(app),argc,argv);
 g_object_unref(app);

 return status;
}