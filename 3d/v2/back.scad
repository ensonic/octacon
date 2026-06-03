// octacon bottom case
// openscad -o back.stl back.scad
// f3d back.stl

// wall thickness
wd=2.0;
wd2=wd/2.0;

// corner radius
corr=3;
cord=corr*2;
coff=corr/2;

// m3 screw hole diameter
m3d=3.2; // extra size to cover 3d print thickness

// case size
casew=160.0 + (2 * wd);
casew2=casew/2.0;
// case height space: leave some space to make the pcb fit
casehs=0.8;
caseh=100.0 + (2 * wd) + casehs; 
caseh2=caseh/2.0;
// case depth: 20 mm screw - 4mm for inserts on the other side
// 16 mm is enough to hold the base pcb with the pico-2
cased=16;
cased2=cased/2.0;

// number of line segments for circles
$fn=25; // [0:1:50]

// might be overridden by the Makefile to generate partial object
test=false;

/* [PCB size] */
// pcb width
pcbw=150.0;
pcbw2=pcbw/2.0;
// pcb height
pcbh=100.0;
pcbh2=pcbh/2.0;

if (test==true) {
    echo("TEST MODE ACTIVE", test);
}

difference() {
    union() {
        difference() {
            // main body
            cube([casew,caseh,cased],center=true);

            // space for inside
            translate([0,0,wd]) { cube([casew - (2.0 * wd), caseh - (2.0 * wd), cased-wd],center=true); }
            
            // rounded corners
            translate([-(casew2-corr),-(caseh2-corr),0]) { round_corner(cased+5, cord, -coff, -coff); }
            translate([+(casew2-corr),-(caseh2-corr),0]) { round_corner(cased+5, cord, +coff, -coff); }
            translate([-(casew2-corr),+(caseh2-corr),0]) { round_corner(cased+5, cord, -coff, +coff); }
            translate([+(casew2-corr),+(caseh2-corr),0]) { round_corner(cased+5, cord, +coff, +coff); }

            // holes for case screws
            translate([-(casew2-3.5),-(caseh2-3.5),0]) { screw_hole(cased, m3d); }
            translate([+(casew2-3.5),-(caseh2-3.5),0]) { screw_hole(cased, m3d); }
            translate([-(casew2-3.5),+(caseh2-3.5),0]) { screw_hole(cased, m3d); }
            translate([+(casew2-3.5),+(caseh2-3.5),0]) { screw_hole(cased, m3d); }
            
            // holes for base screws
            translate([-(pcbw2-2.5),-(pcbh2-2.5),0]) { screw_hole(cased, m3d); }
            translate([+(pcbw2-2.5),-(pcbh2-2.5),0]) { screw_hole(cased, m3d); }
            translate([-(pcbw2-2.5),+(pcbh2-2.5),0]) { screw_hole(cased, m3d); }
            translate([+(pcbw2-2.5),+(pcbh2-2.5),0]) { screw_hole(cased, m3d); }
            
            // usb hole (in inch grid: ~ 33-37)
            // micro-b plug body: max 11.7 mm * 8.5 mm
            // micro-b plug: 7mm x 3mm
            // on the pico-2 the micro-usb socket extends ~ 2mm beyond the board
            // hence leaving space for the plug should be enough
            // from the base of the board to top of the usb it is 16mm
            // TODO: we might need so hole on the front side too
            // z: 14mm - (cased2 - wd)
            // x (just need the middle): startpin=33, -1 (to start a zero), +3 (to get middle of the 6 pins)
            translate([-(pcbw2-((33-1)+3)*2.54),+caseh2, 15-(cased2-wd)]) { cube([8.0, wd*4, 4], center=true);}

            // debug header hole (in inch grid: 21-24)
            // 11.0 x 3.0 mm
            // the debug headers extend ~ 1 mm beyond the pcb
            // startpin=21, -1 (to start a zero), +2 (to get middle of the 4 pins)
            translate([-(pcbw2-((21-1)+2)*2.54),+caseh2,-cased2+(wd+5)]) { cube([11.0, wd*4, 3.5], center=true);}
            
            // groves for the matching ridges on the bottom
            translate([-(casew2-wd),+5,cased2]) { cube([wd,10,10], center=true); }
            translate([+(casew2-wd),-5,cased2]) { cube([wd,10,10], center=true); }
            translate([+5,-(caseh2-wd),cased2]) { cube([10,wd,10], center=true); }
            translate([-5,+(caseh2-wd),cased2]) { cube([10,wd,10], center=true); }
        }

        // tubes for case screws
        // 3.5 == (wd + wd) - .5 (thickness of screen wall / 2)
        translate([-(casew2-3.5),-(caseh2-3.5),wd2]) { screw_tube(cased-wd, m3d); }
        translate([+(casew2-3.5),-(caseh2-3.5),wd2]) { screw_tube(cased-wd, m3d); }
        translate([-(casew2-3.5),+(caseh2-3.5),wd2]) { screw_tube(cased-wd, m3d); }
        translate([+(casew2-3.5),+(caseh2-3.5),wd2]) { screw_tube(cased-wd, m3d); }
        
        // tubes for the base screw
        translate([-(pcbw2-2.5),-(pcbh2-2.5),-(cased2-3.4)]) { screw_tube(1, m3d); }
        translate([+(pcbw2-2.5),-(pcbh2-2.5),-(cased2-3.4)]) { screw_tube(1, m3d); }
        translate([-(pcbw2-2.5),+(pcbh2-2.5),-(cased2-3.4)]) { screw_tube(1, m3d); }
        translate([+(pcbw2-2.5),+(pcbh2-2.5),-(cased2-3.4)]) { screw_tube(1, m3d); }

        // ridges for the matching groves on the bottom
        translate([-(casew2-wd),-5,cased2]) { rotate([0,+5,0]) { cube([wd,10,10], center=true); }}
        translate([+(casew2-wd),+5,cased2]) { rotate([0,-5,0]) { cube([wd,10,10], center=true); }}
        translate([-5,-(caseh2-wd),cased2]) { rotate([-5,0,0]) { cube([10,wd,10], center=true); }}
        translate([+5,+(caseh2-wd),cased2]) { rotate([+5,0,0]) { cube([10,wd,10], center=true); }}
    }

    // in test-mode generate only parts of the case
    translate([(test==true ? 0 : casew*10), 0, 0]) {
        translate([casew2,0,0]) { cube([casew, caseh+10, cased+10], center=true); }
        translate([0,-caseh2,0]) { cube([casew+10, caseh, cased+10], center=true); }
    }
}

module round_corner(h, d, x, y) {
    r=d/2;
    difference() {
        translate([x,y,0]) { cube([r+0.1,r+0.1,h], center=true); }
        cylinder(h=h+2, d=d, center=true);
    }    
}

module screw_tube(h, d) {
    difference() {
        cylinder(h=h, d=d+2, center=true);
        cylinder(h=h+2, d=d, center=true);
    }
}

module screw_hole(h, d) {
    union() {
        cylinder(h=h+5, d=d, center=true);
        translate([0, 0, -(h-wd)/2]) { cylinder(h=wd+.1, d1=d*2, d2=d, center=true); }
    }
}
