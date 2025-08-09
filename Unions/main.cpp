#include <stdio.h>
#include <stdint.h>
#include <string.h>

struct Header 
{
	uint16_t type;
	uint16_t length;
	uint32_t data;
};

struct MyStruct 
{
	union NetworkPacket 
	{
		Header header;
		uint8_t raw_bytes[8];
	} data;
};

// Function to send raw bytes over network (simulated)
void send_packet(uint8_t* bytes, size_t size) {
	printf("Sending packet: ");
	for (size_t i = 0; i < size; i++) {
		printf("%02X ", bytes[i]);
	}
	printf("\n");
}

// Function to receive and parse packet (simulated)
void receive_packet(uint8_t* received_bytes) {
	MyStruct packet;

	// Copy received bytes into union
	memcpy(packet.data.raw_bytes, received_bytes, 8);

	// Access as structured data
	printf("Received packet:\n");
	printf("  Type: %u\n", packet.data.header.type);
	printf("  Length: %u\n", packet.data.header.length);
	printf("  Data: 0x%08X\n", packet.data.header.data);
}

int main() {
	MyStruct packet;

	// Method 1: Build packet using structured approach
	printf("=== Building packet with structured data ===\n");
	packet.data.header.type = 1001;      // Message type
	packet.data.header.length = 256;     // Payload length
	packet.data.header.data = 0xDEADBEEF; // Some data

	printf("Packet contents:\n");
	printf("  Type: %u\n", packet.data.header.type);
	printf("  Length: %u\n", packet.data.header.length);
	printf("  Data: 0x%08X\n", packet.data.header.data);

	// Send as raw bytes
	send_packet(packet.data.raw_bytes, sizeof(packet));

	printf("\n=== Receiving and parsing packet ===\n");
	// Simulate received raw bytes (little-endian format)
	uint8_t received_data[8] = { 0xE9, 0x03, 0x00, 0x01, 0xEF, 0xBE, 0xAD, 0xDE };
	receive_packet(received_data);

	printf("\n=== Manual byte manipulation ===\n");
	// Method 2: Directly manipulate raw bytes
	MyStruct raw_packet;
	raw_packet.data.raw_bytes[0] = 0x42; // Type low byte
	raw_packet.data.raw_bytes[1] = 0x13; // Type high byte
	raw_packet.data.raw_bytes[2] = 0xFF; // Length low byte
	raw_packet.data.raw_bytes[3] = 0x00; // Length high byte
	raw_packet.data.raw_bytes[4] = 0x01; // Data bytes
	raw_packet.data.raw_bytes[5] = 0x02;
	raw_packet.data.raw_bytes[6] = 0x03;
	raw_packet.data.raw_bytes[7] = 0x04;

	printf("Raw bytes set, interpreted as structure:\n");
	printf("  Type: %u\n", raw_packet.data.header.type);
	printf("  Length: %u\n", raw_packet.data.header.length);
	printf("  Data: 0x%08X\n", raw_packet.data.header.data);

	return 0;
}