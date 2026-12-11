# gdb -q -x sessions/3-shapes.gdb ../starter/build/debug/shapes
# Every area is 0.00. Which area() is called?
break shapes.cpp:42
run
print s
set print object on
ptype s
print shapes
print sizeof(Shape)
print sizeof(Circle)
