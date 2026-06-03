// octacon led diffusor
// openscad -o led.stl led.scad
// f3d led.stl
//
// slicer settings:
// - normal (0.15mm)
// - infill pattern=tri-hexagon
//
// Use transparent PLA

// wall thickness
wd=2.0;

// led width
lw=14;
// led height
lh=4;

union() {
    cube([lw,lh, wd], center=true);
    translate([0,0,-wd/2]) { cube([lw+2,lh+2,0.25],center=true); }
}
