$fn = 100;

width = 40;
height = 40;
lenght = 50;

border_thickness = 2;
antenna_hole_d = 11;

usb_offset = 4;

text_size = 3;
text_depth = 0.8;

twohole_d1 = 5;
twohole_d2 = 11;
twohole_offset = 6;

module usb_c_hole(wall, clearance = 0.3) {
    w = 8.3 + 2*clearance;   // ширина
    h = 2.5 + 2*clearance;   // высота

    // Скруглённый прямоугольник (hull из двух цилиндров)
    translate([0, 0, 0])
        rotate([90, 0, 0])
            linear_extrude(height = wall + 2, center = true)
                hull() {
                    translate([-(w/2 - h/2), 0]) circle(r = h/2, $fn = 32);
                    translate([ (w/2 - h/2), 0]) circle(r = h/2, $fn = 32);
                }
}

difference() {
    cube([lenght, width, height]);
    translate([border_thickness , border_thickness , border_thickness ]) {
        cube([lenght, width - (border_thickness * 2), height - (border_thickness * 2)]);
    }
    
    translate([-0.5, width / 2, border_thickness + (antenna_hole_d / 2)]) {
        rotate([0, 90, 0]) {
            cylinder(border_thickness + 1, antenna_hole_d / 2, antenna_hole_d / 2);
        }
    }
    
    translate([border_thickness / 2, width / 2, height - border_thickness - usb_offset]) {
        rotate([0, 0, 90]) {
            usb_c_hole(border_thickness);
        }
    }
    
    translate([-0.5, (width / 2) - twohole_offset, height / 2]) {
        rotate([0, 90, 0]) {
            cylinder(border_thickness + 1, twohole_d1 / 2, antenna_hole_d / 2);
        }
    }
    
    translate([-0.5, (width / 2) + twohole_offset, height / 2]) {
        rotate([0, 90, 0]) {
            cylinder(border_thickness + 1, twohole_d2 / 2, antenna_hole_d / 2);
        }
    }
}
