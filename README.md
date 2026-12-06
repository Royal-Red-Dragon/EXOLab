# EXOLab
EXOLab, Expert EXO Engineering. An overhaul of the Exos in Helldivers 2, allowing full customization and more.

Morgunson Arsenel presents the next step in dispensing democracy with their patented exosuits: Modularity! 
With a diverse selection of components, weapons, and even Exos, Helldivers can tune their fighting walkers for their preferred style of combat and deliver MAXIMUM LIBERATION!

REQUIREMENTS:
- HellForge 0.5.0
- Bingus Shared Loader

Press F6 on the Super Destroyer to open the EXOLab menu and build your loadouts.
- Save and Load multiple loadout profiles in the management menu.
- Pressing Deploy updates your currently active profile with your selection and closes the menu.
- Escape can close the menu without updating.

Most keybindings are editable in the Bingus bindings menu.
Default controls are:

- Left Shift - Sprint
  
- Space - Jump Jets (Pressing and holding Space on its own fires the jets for vertical lift. Pressing Space along with any directional keys fires the jets for thrust dashing. Holding Space after any launch turns off the descent thrusters for faster falling if needed.)

- Scroll Wheel - Camera distance in third-person view and Zoom control in Optics View.

- B - Optics View
  
- H - Horn
  
- G - Support Utility
  
- T - Auxiliary Utility
  
- R - Reload


----


Known Issues and Things to be aware of:

- Multiplayer is more unstable than solo. Most features work in solo without issues.

- Due to a limit in the HellForge SDK, there is currently a limit on how many Exos can be registered at a time. Table 314 appears to be where Exos are registered; it only has 12 slots, and 6 are already taken: 4 are taken by the vanilla Exosuits and 2 by the two variants of Automaton Strider, Scout and Reinforced. For EXOLab to work the way I want it to, all Frame variants need to be registered once per player, meaning that for the three default frames, Scout, Patriot, and Assault, I'd need 12 slots to register them all for every player. 

  - As such, I've had to temporarily disable the Patriot Frame and implement a Frame limit per type to make a pool of sorts: 4 Scouts and 2 Assault are available, allowing for any combination thereof in a team, with the only limit being a max of 2 Assault Frame loadouts deployed into a mission at one time. 
  - Unfortunately, this will be the case until this table function is expanded in Hellforge or there's some way to bypass it. (Or I find out I'm just completely missing how to fix it, which is quite likely)

- The game doesn't recapture the mouse after launching into a mission.
- - Working on a fix. For now, you can either press F8 to open the HellForge editor, click inside the menu, and then close the editor, or Alt+Tab out and back into the game.

- The Repulsor Support Utility does not have any visuals or sounds yet, but it does stagger nearby enemies when fired.

- The Tesla Cannon may cause a crash on boarding an Exo with it equipped. Additionally, it's firing function has been disabled to try and find the cause of the crashing.

- The Repair and Resupply stratagem is a heavy work in progress and is nowhere near being complete.

- The right-arm variant of the ballistic Shield currently has no attack of its own and could crash if you try to attack with it.

- Currently, when you join a game in progress, neither the dynamic icons nor the text updates in the stratagem menu to reflect what everyone has equipped.

- The Assault's chin gun firing effects and projectile are currently not visible or audible to anyone except the pilot of the Assault Frame firing it.

- Some utilities, passives, and other equipment might not interact or affect each other, the Frame, or weapons as they should. Keep an eye out and let me know.

- Expect occasional random crashes that occur when you or teammates call in or board their Exos. I've fixed a few causes already, but there are most likely more. 



In all cases of bugs, please feel free to reach out to me with what's wrong and provide me with the log file "mod-somethinglurks.mech-lab.log" from the session in question.
For crashes and such, a zip of the full session logs would be very helpful.
