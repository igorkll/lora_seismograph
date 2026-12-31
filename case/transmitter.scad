$fn = 100;

width = 50;
height = 50;
lenght = 60;

border_thickness = 2;
antenna_hole_d = 11;

switch_width = 14.5;
switch_height = 8.5;

usb_offset = 4;
usb_offset_two = 12;

text_size = 3;
text_depth = 0.8;
text_usb_offset = -5;

usb_1_text = "зарядка";
usb_2_text = "сервис";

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
    
    translate([-0.5, (width / 2) - (switch_width / 2), (height / 2) - (switch_height / 2)]) {
        cube([border_thickness + 1, switch_width, switch_height]);
    }
    
    translate([border_thickness / 2, (width / 2) - usb_offset_two, height - border_thickness - usb_offset]) {
        rotate([0, 0, 90]) {
            usb_c_hole(border_thickness);
        }
    }
    
    translate([border_thickness / 2, (width / 2) + usb_offset_two, height - border_thickness - usb_offset]) {
        rotate([0, 0, 90]) {
            usb_c_hole(border_thickness);
        }
    }
    
    translate([text_depth, (width / 2) + usb_offset_two, (height - border_thickness - usb_offset) + text_usb_offset])
        rotate([90, 0, 90 + 180])
            linear_extrude(height = text_depth + 1)
                text(
                    usb_1_text,
                    size = text_size,
                    halign = "center",
                    font = "DejaVu Sans:style=Bold"
                );
    
    translate([text_depth, (width / 2) - usb_offset_two, (height - border_thickness - usb_offset) + text_usb_offset])
        rotate([90, 0, 90 + 180])
            linear_extrude(height = text_depth + 1)
                text(
                    usb_2_text,
                    size = text_size,
                    halign = "center",
                    font = "DejaVu Sans:style=Bold"
                );
}
