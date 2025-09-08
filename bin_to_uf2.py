#!/usr/bin/env python3
"""
Script para converter arquivo .bin para .uf2
Compatível com Raspberry Pi Pico (RP2040)
"""
import sys
import struct

# Constantes UF2
UF2_MAGIC_START0 = 0x0A324655
UF2_MAGIC_START1 = 0x9E5D5157
UF2_MAGIC_END = 0x0AB16F30
FLASH_BASE = 0x10000000
PAGE_SIZE = 256
FAMILY_ID = 0xe48bff56  # RP2040

def create_uf2_block(data, address, block_num, total_blocks):
    """Cria um bloco UF2 de 512 bytes"""
    block = bytearray(512)
    
    # Magic numbers
    struct.pack_into('<I', block, 0, UF2_MAGIC_START0)
    struct.pack_into('<I', block, 4, UF2_MAGIC_START1)
    
    # Flags (0x00002000 = family ID present)
    struct.pack_into('<I', block, 8, 0x00002000)
    
    # Target address
    struct.pack_into('<I', block, 12, address)
    
    # Payload size (sempre 256 bytes)
    struct.pack_into('<I', block, 16, PAGE_SIZE)
    
    # Block number e total
    struct.pack_into('<I', block, 20, block_num)
    struct.pack_into('<I', block, 24, total_blocks)
    
    # Family ID
    struct.pack_into('<I', block, 28, FAMILY_ID)
    
    # Payload (dados)
    block[32:32+len(data)] = data
    
    # Magic final
    struct.pack_into('<I', block, 508, UF2_MAGIC_END)
    
    return bytes(block)

def bin_to_uf2(bin_file, uf2_file):
    """Converte arquivo .bin para .uf2"""
    try:
        with open(bin_file, 'rb') as f:
            bin_data = f.read()
        
        print(f"📁 Arquivo .bin: {len(bin_data)} bytes")
        
        # Calcula número total de blocos
        total_blocks = (len(bin_data) + PAGE_SIZE - 1) // PAGE_SIZE
        print(f"📦 Total de blocos UF2: {total_blocks}")
        
        with open(uf2_file, 'wb') as f:
            for i in range(total_blocks):
                start = i * PAGE_SIZE
                end = min(start + PAGE_SIZE, len(bin_data))
                page_data = bin_data[start:end]
                
                # Preenche com zeros se necessário
                if len(page_data) < PAGE_SIZE:
                    page_data += b'\x00' * (PAGE_SIZE - len(page_data))
                
                address = FLASH_BASE + start
                block = create_uf2_block(page_data, address, i, total_blocks)
                f.write(block)
        
        print(f"✅ Arquivo .uf2 criado: {uf2_file}")
        print(f"📊 Tamanho final: {total_blocks * 512} bytes")
        
    except Exception as e:
        print(f"❌ Erro: {e}")
        return False
    
    return True

if __name__ == "__main__":
    if len(sys.argv) != 3:
        print("Uso: python bin_to_uf2.py <arquivo.bin> <arquivo.uf2>")
        sys.exit(1)
    
    bin_file = sys.argv[1]
    uf2_file = sys.argv[2]
    
    success = bin_to_uf2(bin_file, uf2_file)
    sys.exit(0 if success else 1)
