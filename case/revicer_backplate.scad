width = 40;
height = 40;

border_gap = 0.15;

thickness = 2;
border_thickness = 2 + border_gap;

insertion_len = 5;

cube([thickness, width, height]);
translate ([-insertion_len, border_thickness, border_thickness]) {
    cube([insertion_len, width - border_thickness * 2, height - border_thickness * 2]);
}

