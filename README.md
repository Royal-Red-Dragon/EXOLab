# EXOLab
**EXOLab, Expert EXO Engineering.** 
An overhaul of the Exos in Helldivers 2, allowing full customization and more.

Morgunson Arsenel presents the next step in dispensing democracy with their patented exosuits: Modularity! 
With a diverse selection of components, weapons, and even Exos, Helldivers can tune their fighting walkers for their preferred style of combat and deliver MAXIMUM LIBERATION!

**REQUIREMENTS:**
- HellForge 0.5.0
- Bingus Shared Loader

----

**IMPORTANT: Currently, any mods that add their own Exosuits are incompatible with EXOLab. See *Known Issues* for more info.**

----

Press **F6** on the Super Destroyer to open the EXOLab menu and build your loadouts.
- Save and load multiple loadout profiles in the management menu.
- Pressing Deploy updates your currently active profile with your selection and closes the menu.
- Escape can close the menu without updating.

Most keybindings are editable via the Vanilla Plus Megapack - Mod Bindings Menu.
Default controls are:

- Left Shift - Sprint
  
- Space - Jump Jets (Pressing and holding Space on its own fires the jets for vertical lift. Pressing Space along with any directional keys fires the jets for thrust dashing. Holding Space after any launch turns off the descent thrusters for faster falling if needed.)

- Scroll Wheel - Camera distance in third-person view and Zoom control in Optics View.

- B - Optics View
  
- H - Horn
  
- G - Support Utility
  
- T - Auxiliary Utility
  
- R - Reload

**If your Health HUD map-hiding function gets desynced due to pressing Tab and is invisible, pressing Escape with your map closed should fix it.**


----

**CHANGE LOG:**

- v0.14.158: **Asset Isolation and More Bug Fixes**
	- Added EXOLab's first piece of personal equipment, the R/LAS-22 Mender. Based on the LAS-7 Dagger, the Mender is a short-range laser repair tool that repairs friendly vehicles for 3% of their max health per second, and while it deals 0 damage, it is still able to set enemies on fire if needed.
	- Updated the Ballista's targeting system. Now, the weapons remain on standby until their respective fire button is held down, which activates their searching systems, and upon acquiring a target, releasing the button will launch the missile. Additionally, each weapon arm has been given its own independent targeting system, allowing the pilot to fire at two separate targets, if needed.
	- Added a registration failure message that will alert you if EXOLab was unable to register any of its mechs or weapons due to a conflict with another mod.
	- Streamlined and standardized all EXOLab diagnostics, and added additional diagnostics for any network and game stability problems.
	- Isolated as much of EXOLab's content from the vanilla content as possible to reduce the chance of problems from other mods that modify the vanilla data.
	- Added a delayed check that triggers one second after entering any EXOLab mech to make sure that all of the systems properly activate.
	- In the event of a Prometheus reactor meltdown, the mech that caused the overheat detonation will be destroyed regardless of its current health.
	- Reduced the rate of fire of the Albatross' guns from 1600 to 1000.

- v0.14.126: **Performance and Bug Fixes**
	- Increased performance. Should be fewer frame drops now. *Fingers crossed.*
	- Improved multiplayer stability.
	- Assault Frame chin gun is now properly synced between Hosts and Clients. Custom model coming in a later update.
	- Reduced the harshness and volume of the locking sound effects. A full rework of the sound system is coming soon to make it less annoying.
	- Mid-mission joining should now properly populate the stratagem slots for the joining clients.
	- Jump Jets now properly play their audio for others to hear.
	- Shifted the Scout Frame's Optics View up a bit to reduce the clipping a bit more. I'll be doing more adjustments in the future to try and eliminate the clipping fully.
	- Added the first version of the Albatross Heavy Dropship, a large and heavily armed transport craft specifically for delivering EXOLab mechs!

- v0.14.104: **Initial Testing Release**


----


**KNOWN ISSUES:**

- Multiplayer is more unstable than solo. Most features work in solo without issues.

- **CRITICAL** - Due to a limit in the HellForge SDK, there is currently a limit on how many Exos can be registered at a time. Table 314 appears to be where Exos are registered; it only has 12 slots, and 6 are already taken: 4 are taken by the vanilla Exosuits and 2 by the two variants of Automaton Strider, Scout and Reinforced. For EXOLab to work the way I want it to, all Frame variants need to be registered once per player, meaning that for the three default frames, Scout, Patriot, and Assault, I'd need 12 slots to register them all for every player. 

  - As such, I've had to temporarily disable the Patriot Frame and implement a Frame limit per type to make a pool of sorts: 4 Scouts and 2 Assault are available, allowing for any combination thereof in a team, with the only limit being a max of 2 Assault Frame loadouts deployed into a mission at one time. 
  - Unfortunately, this will be the case until this table function is expanded in Hellforge or there's some way to bypass it. (Or I find out I'm just completely missing how to fix it, which is quite likely)
  - **NOTE: Any mods that add their own Exosuits will be incompatible with EXOLab until the HellForge SDK is expanded to allow for this to be fixed.**

- The game doesn't recapture the mouse after launching into a mission.
  - Working on a fix. For now, you can either press F8 to open the HellForge editor, click inside the menu, and then close the editor, or Alt+Tab out and back into the game.

- The Repulsor Support Utility does not have any visuals or sounds yet, but it does stagger nearby enemies when fired.

- **UPDATE** The Tesla Cannons have been hidden for now while I continue to work on the cause of their crash.

- The Repair and Resupply stratagem is a heavy work in progress and is nowhere near being complete.

- The right-arm variant of the ballistic Shield currently has no attack of its own and could crash if you try to attack with it.

- **NEW** Firing the HE-HOW 120 Howitzer from a Scout frame causes self-damage to the exo.

- Activating the vanilla weapon first-person aim while using a right-arm custom weapon causes the weapon to detach from your mech and float in a fixed spot.
  - Until I can manage to fix it, if you keep running into the issue, try temporarily disabling the game's quick ads option in the menu.

- **FIX IMPLEMENTED** ~~Occasionally, the EXOLabs systems (Heat, Fuel, HUD) fail to activate on an exo.~~
  - ~~For now, it can be fixed by exiting the mech and re-entering it after a couple of seconds.~~
  
- The Ammunition Micro-Foundry has been temporarily disabled. Since the ammunition economy of EXOLab has changed a lot since I created it, the Foundry needs a rework, and it was causing a lot of issues with things like the Reserve Magazines. It will return in the future after it's been properly reworked.

- Some utilities, passives, and other equipment might not interact or affect each other, the Frame, or weapons as they should. Keep an eye out and let me know.

- Expect occasional random crashes that occur when you or teammates call in or board their Exos. I've fixed a few causes already, but there are most likely more. 



**In all cases of bugs, please feel free to reach out to me with what's wrong and provide me with the log file "mod-somethinglurks.mech-lab.log" from the session in question. For crashes and such, a zip of the full session logs would be very helpful.**
