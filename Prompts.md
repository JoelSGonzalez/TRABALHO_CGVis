add the texture floor title into the_floor

load the UV mapping inside the object so the texture stops to seem stretched.

## Player movement, hitbox, and collisions

- move all movement logic to a separate archive

### Player hitbox shape

- create a bean invisible hitbox for the player moving with the camera, no logic yet
- create the invisible hitbox shape and load it moving with the camera
- make so the camera is at the top of the hitbox not the center
- make so that a keypress "O" for example togles the visibility of the shapes
- the "bean" i meant was like a semisphere at the top, ont on the bottom and a cilinder conecting so it is rotationally simetric and easy to compute
- can also be a single big elipsoid
- the visibility toggle stopped working
- do not worry about top collision, there is no jumping here, the shape becomes unreadable from within. make it an elipsoid ending right bellow the camera
- make the elipsoid static temporarilly so i can properly see it when i move around an
- the shape is a bit to big and might strugle to fit throug, make it slimmer
- now its good move with the camera again

### Collision behavior

- now in the movement make it so it checks colision before moving and if detected puts the player at the limit of movement instead
- the walls arent coliding. also instead of not moving at all, adjust movement to valid spot
- keep the main mostly untouched and clean, leting the movement file handle most of it
- fix main
- hide and lock cursor to the game window so that you can move it freely
- move the camera freely
- in a new file, define a cubic bezier curve from the location of "NPC_starting_poit_yard" to "NPC_endpoint" that goes through the door
- add a new curve from the other starting point to the endpoint, the visibility command b should now let me see the resulting curve instead of the player hitbox
- correct the corridor curve to go through the "door" the building entry
- the new path goes through the wall to the door instead of looping around, if necessary chain curves to make cohesive path
- the paths have weird turns simplify to mostly straight-ish lines