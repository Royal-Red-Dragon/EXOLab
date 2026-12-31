# EXOLab
**EXOLab, Expert EXO Engineering.** 
An overhaul of the Exos in Helldivers 2, allowing full customization and more.

Morgunson Arsenal presents the next step in dispensing democracy with their patented exosuits: Modularity! 
With a diverse selection of components, weapons, and even Exos, Helldivers can tune their fighting walkers for their preferred style of combat and deliver MAXIMUM LIBERATION!

**DEVELOPMENT BUILD - v0.14.252**

Follow the [installation instructions](INSTALL.md) to assemble the Scout 07 R8 files and restore the shared assets before launching HellForge.

**REQUIREMENTS:**
- HellForge 0.5.0
- Bingus Shared Loader

----

**IMPORTANT: Currently, any mods that add their own Exosuits are incompatible with EXOLab. See *Known Issues* for more info.**

----

Head to the new terminals on the Super Destroyer to open the EXOLab menu and build your loadouts.
- Save and load multiple loadout profiles in the management menu.
- Pressing Deploy updates your currently active profile with your selection and closes the menu.
- Escape can close the menu without updating.

Most keybindings are editable via the Vanilla Plus Megapack - Mod Bindings Menu.
Default controls are:

- Left Shift - Sprint
  
- Space - Jump Jets (Pressing and holding Space on its own fires the jets for vertical lift. Pressing Space along with any directional keys fires the jets for thrust dashing. Holding Space after any launch turns off the descent thrusters for faster falling if needed.)

- Scroll Wheel - Camera distance in third-person view and Zoom control in Optics View and Scope View.

- B - Optics View
  
- H - Horn
  
- G - Support Utility
  
- T - Auxiliary Utility
  
- R - Reload

- 1 - Left Arm Secondary Function

- 2 - Right Arm Secondary Function

**CONTROLLER SUPPORT:**

- Use an XInput controller or enable Steam Input with a gamepad layout.
- Press A at an EXOLab terminal. Move the cursor with the left stick, scroll with the right stick, select with A, and go back with B.
- While piloting, press LB or RB for your Support or Auxiliary Utility. Press left or right on the D-pad for the corresponding arm's Secondary Function.
- Select Controller Help in the EXOLab menu for the full control list.

**EQUIPMENT EDITOR:**

- Open Settings in the EXOLab terminal and select Equipment Editor. Pick a Frame, weapon, Utility, Reactor, or Passive, then select Save Tuning and restart the game.
- Each weapon has one set of adjustments for both arms. You can still fire, reload, and switch modes independently.
- In multiplayer, the host's EXOLab tuning applies to the squad. You can view it in the editor while your own settings stay on standby. Your settings return when you leave the lobby.
- For changes made directly in HellForge's editor, enable host stat sharing to cover fields outside EXOLab's editor.

**If your Health HUD map-hiding function gets desynced due to pressing Tab and is invisible, pressing Escape with your map closed should fix it.**


----

**CHANGE LOG:**

- v0.14.252: **Field Adjustments** (Development)
	- Reworked the Scout Frame with a slimmer reconnaissance chassis and new leg animations.
		- Corrected boarding orientation, walking movement, and idle balance. Removed the duplicate knee guards.
		- Raised the standing pose by 64 cm, added lift and compression to each step, and lowered the pilot another 2 cm.
		- Adjusted the Scout's cockpit view and pilot position.
		- Scout 07 R8 uses separate walking and sprinting animations. Base walking speed is 5 m/s and sprint speed is 12.5 m/s.
		- Lengthened the sprint stride by 46% and adjusted step timing to match ground speed.
	- Added controller support for the EXOLab terminals, loadout naming, and Exosuit functions.
	- Added the Equipment Editor to the EXOLab Settings menu.
		- Combined the left and right variants of all 25 weapon pairs into one entry per weapon.
		- Added host-controlled equipment tuning for multiplayer, including players joining a game in progress.
	- Improved compatibility with mods and HellForge edits that change vanilla donor equipment, including the SH-55 Ballistic Shield.
	- Removed the unfinished freelook system and its keybindings.

- v0.14.250: **The Only Good Bug is a Dead Bug**
	- Added one new weapon pair:
		- H/SG-121 Canister Carronades - Heavy, triple-barreled, breach-loading 60mm scattergun with a variable mechanized choke. Secondary function toggles between firing a wide spread of dense medium-penetration canister shot and a tight spread of reduced heavy-penetration grapeshot.
	- Added a new system:
		- Precision Damage - This new system allows precision weapons, currently only the DU/AM-108 AMCs, to deliver critical damage to heavily armored targets by striking their weak spots. 
			- Striking a weak spot with a precision weapon will multiply that projectile's damage on a tiered scale, mostly based on the relative difficulty the weak spot would be to hit. 
			- The ctitical multipliers scale between 2x, 3x, and 4x. 
			- Successful critical hits and their tier are reported on the HUD.
	- Added a new settings menu to the EXOLab terminal. Not many options currently, but included are some HUD settings and the option to only have one EXOLab terminal spawn on your ship.
	- Minor HUD Refresh - New reticles for all weapons with unique family-specific ones to allow better targeting readability, featuring more dynamic elements and animations for better feedback.
	- Buffs:
		- MGL-33 Cluster Grenade Launchers 
			- Greatly increased damage of the main grenade and each bomblet to compensate for reducing the bomblet count for stability reasons.
				- Increased primary grenade damage to 200% of donor base damage.
				- Increased bomblet damage to 250% of donor base damage.
		- Packhorse Auxiliary Utility now also grants +50% ammunition to weapons that reload from ammunition reserves.
	- Nerfs:
		- Maximum Armor Rating: Reduced from 8 to 6 across EXOLab frames and components so anti-tank weapons can actually damage a heavily armored mech. 
			- Armor exceeding the new cap continues to convert into 5% additional health per excess point.
	- Fixes:	
		- DU/AM-108 Anti-Material Cannons
			- Integrated the new Precision Damage system.
			- Overhauled scoped aiming and projectile alignment.
			- Improved accuracy at extreme distances.
			- Added dedicated scoped and third-person reticles.
			- Added weapon alignment, traversal, muzzle obstruction, and near-hit indicators.
		- Gladius Pulse Lasers 
			- Improved visual-effect resource loading.
			- Added diagnostics for missing projectile and tracer effects.
		- EXOLab Missile Guidance System 
			- Improved compatibility with other mods utilizing missile guidance systems. 
			- Reduced unnecessary Swarm Launcher missile registrations. 
			- Improved targeting audio playback and lock-state handling.
		- Increased EXOLab asset isolation to hopefully resolve more issues caused by mod conflicts and changes to vanilla stats.
		- Disabled the autocannon shell ejection on the Albatross. No more brass rain of shells way bigger than what the ship was firing.
		- As mentioned in the setting addition, you can now toggle a compact terminal option in the EXOLab settings to reduce the 4 consoles to just the leftmost one.
		- Improved energy weapon heat generation and firing-state tracking.
		- Fixed situations where stale HUD or map states could interfere with weapon resource accounting.
		- Improved map input and health HUD visibility handling.
		- Improved compatibility with custom WAV files containing additional metadata.
		- Improved compatibility with mods modifying vanilla weapon and projectile records.
		- Added weapon registration safeguards to prevent deployment with unavailable or invalid equipment.
		- Added detailed in-game equipment validation warnings identifying affected weapons and failure reasons.
		- Preserved saved loadouts containing unavailable equipment so players can replace affected components.
		- Improved deployment validation for multiplayer sessions.
	
- v0.14.222: **Nexus Release**
	- The first public release via Nexus!
	- Added one new weapon pair:
		- MGL-33 Cluster Grenade Launchers - A heavy grenade launcher firing explosive cluster grenades in quick 3-round bursts. Excellent for wide-area chaff clearing.
	- Added one new vehicle support stratagem:
		- B/LAS-4040R Monkey Wrench - A short-range, heavy repair laser fed by a backpack power cell. Possesses an advanced diagnostic scanner and improved repair speed.
	- Submitted the proposed fixes for the Component 314 limitations to the HellForge devs.

- v0.14.213: **Arsenal Expansion**
	- Added three new weapon pairs:
		- MLS/FAF-57 Swarm Launcher - Wide-beam, multi-track radar system linked to a battery of highly maneuverable missiles. Able to independently track and fire a missile at 6 separate targets per salvo.
		- Piledriver - Close-range impact ram with a reloadable charge and heavy armor penetration, originally meant for construction purposes.
		- DU/AM-108 Anti-Material Cannon - Precision cannon firing 40mm tungsten-core depleted uranium ammunition from a four-round magazine. Equipped with an 8x arm-mounted optic.
	- Revamped the models of both frames:
		- Both frames now have semi-decent materials and properly match whatever skin you have equipped to the vanilla Patriot.
		- The Scout now has shoulders to better carry larger weapons.
		- The Assault's excited kneeflaps have been hidden. However, she's still as excited as ever to spread democracy.
	- Added the possibility for EXOLab weapons with secondary functionality. For now, the only weapons that use this are the Anti-Material Cannons for their Scope view, but more will come in the future.

- v0.14.195: **Terminals, Plasmas, Resupplies, and Climates**
	- Added four new terminals to the Super Destroyer that allow you and your squad access to the EXOLab while freeing up F6 for other mods. The option to bind a key to open EXOLab is still in the binding menu, but it has been set to unbound as default. (Though if you manually bound it previously, it should still retain that)
	- Added EXOLab's first plasma weapon, the H/PLAS-919 Phased Plasma Repeaters! Plasma weapons are built around having a very small, non-resupply-able magazine that slowly refills itself using the mech's fuel reserves when not firing.
	- Added a fully reworked vehicle resupply system that's hopefully engaging and encourages teamwork alongside the Mender sidearm, giving those who like to be support a more active role in vehicle operations. 
		- With the new Vehicle Resupply Pod stratagem, you can call down a pod that contains two Vehicle Resupply Crates. 
		- These crates can be picked up and carried to the rear of the mech or vehicle you're wanting to resupply, where a prompt will appear to show you the current ammunition of the vehicle. 
		- Just hold RMB, and after a few seconds the crate will be consumed to resupply 25% of that vehicle's ammunition in every gun/utility. The Gunner FRV gets fully reloaded with just one crate.
	- Integrated the EXOLab Heat system with the game's Extreme Cold and Extreme Heat planetary modifiers. 
		- Cold planets reduce maximum heat capacity (-25%), but cooling starts almost instantly with increased speed (0.10s delay, +30% speed). 
		- Hot planets have a larger maximum heat capacity (+30%), but with much slower cooling (-30%).
	- Added new Passives:
		- "Environmental Insulation" - Halves the negative effects Climate has on the heat system while keeping all of the positives.
		- "Motivator Fuel Conversion" - Converts an exo's sprint system to consume fuel instead of generating heat to operate.
	- Added new Utilities: 
		- "Perimeter Burn" - Support Utility - Fires 4 incendiary canisters in a fan spread 12m in front of the exo, laying down large pools of flame. (BUG - Fire Pools only appear on the Host's side. Top priority to fix.)
		- "Huntsman Radar Array" - Auxiliary Utility - Gives equipped guided missiles +75% Lock-on Range and increased lock-on speed.
	- Reworked the Super Destroyer Guidance Uplink: It still allows guided weapons to lock on to targets behind obstacles like terrain, but it also now displays the name of the target and its current health, allowing for better target selection especially when your target is obscured.
	- Enhanced the Registration Failure alert with more info to help you track down a conflicting mod easier.
	- Fixed both M-103 Auto-turret Utilities so they should both properly appear now on both Frames, even if equipped to both shoulders.
	- Tentatively fixed exos damaging themselves when firing the howitzers.
	- Increased the Scout Frame's base armor a bit after a test made me discover that stepping on a fire hydrant immediately destroyed a full-health Scout. Will adjust further as needed.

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

- Scout 07 R8 is a development test. Earlier sprint builds could crash on boarding. Test boarding and sprint transitions solo before using R8 in co-op. See [the test checklist](EXOLab-252-Testing.txt).

- After a mid-mission join or host migration, some equipment changes may require a return to the ship and a fresh deployment.

- Multiplayer is more unstable than solo. Most features work in solo without issues.

- **CRITICAL** - Due to a limit in HellForge, there is currently a limit on how many Exos can be registered at a time. Table 314 appears to be where Exos are registered; it only has 12 slots, and 6 are already taken: 4 are taken by the vanilla Exosuits and 2 by the two variants of Automaton Strider, Scout and Reinforced. For EXOLab to work the way I want it to, all Frame variants need to be registered once per player, meaning that for the three default frames, Scout, Patriot, and Assault, I'd need 12 slots to register them all for every player. 

  - As such, I've had to temporarily disable the Patriot Frame and implement a Frame limit per type to make a pool of sorts: 4 Scouts and 2 Assault are available, allowing for any combination thereof in a team, with the only limit being a max of 2 Assault Frame loadouts deployed into a mission at one time. 
  - Unfortunately, this will be the case until this table function is expanded in Hellforge.
  - **NOTE: Any mods that add their own Exosuits will be incompatible with EXOLab until this is fixed.**

- The game doesn't recapture the mouse after closing the EXOLab menu.
  - Working on a fix. For now, Alt+Tabbing out and back into the game works.

- The Repulsor Support Utility does not have any visuals or sounds yet, but it does stagger nearby enemies when fired.

- The fire pools left by the Perimeter Burn Support Utility's grenades only appear for the host. Clients cannot see, hear, or be damaged by them.

- The right-arm variant of the ballistic Shield currently has no attack of its own and could crash if you try to attack with it.

- Activating the vanilla weapon first-person aim while using a right-arm custom weapon causes the weapon to detach from your mech and float in a fixed spot.
  - Until I can manage to fix it, if you keep running into the issue, try temporarily disabling the game's Dynamic Aim option in the menu.

- Some utilities, passives, and other equipment might not interact or affect each other, the Frame, or weapons as they should. Keep an eye out and let me know.

- Expect occasional random crashes that occur when you or teammates call in or board their Exos. I've fixed many causes already, but there are most likely more. 



**In all cases of bugs, please feel free to reach out to me with what's wrong and provide me with the log file "mod-somethinglurks.mech-lab.log" from the session in question. For crashes and such, a zip of the full session logs would be very helpful.**
