# Wireless-Traffic-Signal-Preemption-System

​An IoT-enabled emergency vehicle preemption system that dynamically clears traffic intersections for approaching ambulances using direct low-latency wireless communication (ESP-NOW / optional SX1278 LoRa) between an ambulance onboard unit (AMB-07) and a junction controller (JN-04).

​Live 3D Simulation: https://3d-traffic-simulation.netlify.app

​#Overview:  
​
:|Emergency vehicles often lose critical minutes waiting at congested urban intersections. This system automates signal preemption without relying on cellular networks or cloud servers, reducing response times and preventing cross-traffic collisions through a deterministic 8-step handshake and safe clearance cycle.
​
#System Architecture
​
1. Ambulance Node (AMB-07): ESP32 microcontroller with GPS/speed trigger, emergency siren/priority switch, and wireless transceiver broadcasting signed preemption packets.

​2. Junction Controller (JN-04): ESP32 microcontroller connected to traffic signal relay/LED drivers, receiving preemption requests and executing safe phase transitions.
​
3. Primary Wireless Link: ESP-NOW (2.4 GHz, Channel 1) for ultra-low-latency, peer-to-peer communication without Wi-Fi router overhead.
​4. Long-Range Option: SX1278 LoRa (433 MHz) transceiver module for extended line-of-sight and non-line-of-sight urban range.
​8-Step Preemption Workflow
​

1. Detection & Activation: Emergency mode is engaged on AMB-07 when responding to a call.
​
2. Preemption Broadcast: AMB-07 transmits an authenticated priority packet containing vehicle ID, approach direction, and ETA over ESP-NOW Channel 1 (or SX1278 LoRa).
​
3. Reception & Verification: JN-04 receives the packet and validates the source ID and signal proximity.
​
4. Acknowledgment: JN-04 sends an ACK back to AMB-07 confirming receipt of the priority request.
​
5. Safe Clearance Transition: Conflicting green lanes smoothly transition through amber to all-red to clear the intersection safely.
​
6. Green Corridor Hold: The ambulance approach lane turns and stays green while AMB-07 passes through the junction.
​
7. Clearance Confirmation: Once AMB-07 exits the intersection geofence (or timeout expires), it transmits a clearance/release packet.
​
8. Normal Cycle Restoration: JN-04 resumes standard traffic signal timing seamlessly.
​Hardware Components
​2x ESP32 Development Boards (for AMB-07 and JN-04)
​2x SX1278 LoRa Modules (optional long-range fallback)
​Traffic Light LED Matrix / Relay Module (Red, Amber, Green per lane)
​GPS Module (NEO-6M or equivalent for ambulance positioning)
​Priority Toggle Switch & Status Indicator LEDs / Buzzer
​5V / 3.3V Regulated Power Supplies
​

#3D Simulation Testing Instructions
​
1. Open the interactive 3D simulation at https://3d-traffic-simulation.netlify.app
​
2. Observe normal multi-lane traffic signal cycling at junction JN-04.
​
3. Trigger the emergency ambulance (AMB-07) approach scenario.
​
4. Verify the wireless link status (ESP-NOW Channel 1), automatic amber-to-red clearance on cross-traffic, and green corridor activation.
​
5. Confirm normal signal timing resumes after AMB-07 clears the intersection.
​Circuit Schematic & Image Placement
​
Place your generated ESP32 / ESP-NOW / LoRa circuit schematic image in your repository at:
<img width="1376" height="768" alt="circuit-schematic" src="https://github.com/user-attachments/assets/79033a25-8164-4b35-a854-949cf79d0943" />

For a step-by-step breakdown of how the signal controller and relay modules interact, please see the full project repository
link : https://github.com/rahulshivakumar64/Wireless-Traffic-Signal-Preemption-System.git
