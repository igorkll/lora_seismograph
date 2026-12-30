width = 40;
height = 40;
lenght = 60;

border_thickness = 4;

difference() {
    cube([lenght, width, height]);
    cube([lenght - (border_thickness * 2), width - (border_thickness * 2), height - (border_thickness * 2)]);
}
