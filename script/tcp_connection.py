import socket
import threading
import time
import sys
import struct
import math

## ----------------------------
## This script is an example to communicate with the robot using mc_rtc_server cellule in val3
## ----------------------------

# ---------------------------------------------
# Receiver Thread
# ---------------------------------------------
def receive_data(host, port):
    """Continuously connect and receive 6-byte packets."""
    while True:
        recv_socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        try:
            print(f"[RECEIVER] Connecting to {host}:{port}...")
            recv_socket.connect((host, port))
            print("[RECEIVER] Connected successfully and waiting for data...")

            # --- Send initialization message ---
            init_message = "INIT\r"
            recv_socket.sendall(init_message.encode())
            print(f"[RECEIVER] Sent initialization: {repr(init_message)}")

            while True:
                response = recv_socket.recv(24)  # Expect fixed 6-byte packets
                if not response:
                    print("[RECEIVER] Connection closed by server.")
                    break

                # Convert to list of integers
                values = struct.unpack('<6f', response)
                # Convert to list (optional)
                values_deg = [v * (180 / math.pi) for v in values]

                print(f"[RECEIVER] Received floats: {values_deg}")

        except (socket.error, ConnectionRefusedError) as err:
            print(f"[RECEIVER] Connection failed ({err}). Retrying in 2s...")
            time.sleep(2)
            continue

        except KeyboardInterrupt:
            print("\n[RECEIVER] Interrupted by user.")
            break

        finally:
            recv_socket.close()
            print("[RECEIVER] Socket closed.")
            time.sleep(2)  # small delay before retry/reconnect


# ---------------------------------------------
# Transmitter Thread
# ---------------------------------------------
def transmit_data(host, port):
    """Connect to transmitter port and send commands."""
    tx_socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    try:
        print(f"[TRANSMITTER] Connecting to {host}:{port}...")
        tx_socket.connect((host, port))
        print("[TRANSMITTER] Connected successfully!")

        coords = [40.782799860451727, 11.82398038260367, 19.069215389042355, 12.698848214333202, 17.4620155282777, 14.292031673147342]

        packet = struct.pack('<6f', *coords)

        tx_socket.sendall(packet)
        time.sleep(0.5)

        # --- Start receiver thread after initialization ---
        recv_thread = threading.Thread(target=receive_data, args=(host, 11002), daemon=True)
        recv_thread.start()

        print(f"[TRANSMITTER] Sent initialization: {repr(packet)}")

        # --- Enter interactive send loop ---
        while True:
            tx_socket.sendall(packet)
            print(f"[TRANSMITTER] Sent: {repr(packet)}")

    except (socket.error, ConnectionRefusedError) as err:
        print(f"[TRANSMITTER] Socket error: {err}")

    except KeyboardInterrupt:
        print("\n[TRANSMITTER] Interrupted by user.")

    finally:
        tx_socket.close()
        print("[TRANSMITTER] Socket closed.")


# ---------------------------------------------
# Main Entry Point
# ---------------------------------------------
def main():
    host = "172.16.0.8"
    tx_port = 11000   # Transmit port
    print("=== Dual Socket Client Starting ===")

    try:
        transmit_data(host, tx_port)
    except KeyboardInterrupt:
        print("\n[MAIN] Program terminated by user.")
        sys.exit(0)


if __name__ == "__main__":
    main()
