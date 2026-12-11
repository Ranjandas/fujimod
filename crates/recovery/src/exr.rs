use crate::image::{self, File, Packaging, Plan, Result, require};
use serde::{Deserialize, Serialize};
pub(super) mod sd_loader;
#[derive(Clone, Debug, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Exr {
    pub open: u32,
    pub read: u32,
    pub filesystem: u32,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub firmware_transport: Option<crate::exr_firmware::Transport>,
}
pub fn stage(api: &Exr, ram: &[u8]) -> Result<Vec<u8>> {
    require(
        !ram.is_empty() && ram.len() < 0x40000000,
        "Invalid EXR RAM extent",
    )?;
    require(
        api.open & 3 == 0
            && api.read & 3 == 0
            && (0x80000000..0x80002000).contains(&api.open)
            && (0x80000000..0x80002000).contains(&api.read)
            && api.filesystem == 0xfff00000,
        "EXR filesystem ABI differs",
    )?;
    let loader = &sd_loader::LAYOUT.stage;
    let mut bytes = loader.bytes().to_vec();
    relocate_stack(&mut bytes)?;
    require(
        ram.len().is_multiple_of(4),
        "EXR RAM image is not whole words",
    )?;
    word_checksum_loop(&mut bytes)?;
    for (i, value) in [
        api.open,
        api.read,
        api.filesystem,
        ram.len() as u32,
        word_checksum(ram),
    ]
    .into_iter()
    .enumerate()
    {
        image::put(&mut bytes, loader.config + i * 4, value)?;
    }
    require(
        bytes.len() < 0x10000,
        "EXR first read truncates sizes above 65535",
    )?;
    Ok(bytes)
}
/// The compiled stage's `ldr sp, [pc, #0xc]` at 0x24 loads its stack top from 0x38.
const STACK_LOAD: usize = 0x24;
const STACK_LITERAL: usize = 0x38;
/// The compiled stage puts its stack at `0xfff01ff8`, but the EXR and EXR Pro
/// system SRAM is the 4 KiB at `0xfff00000`. On an X-E1 2.71 body the stage
/// faulted on its first push there; with the stack top at `0xfff00ff8` the
/// same stage opened, read and checked `ffuser.bin` and entered it.
const STACK_TOP: u32 = 0xfff00ff8;
fn relocate_stack(bytes: &mut [u8]) -> Result<()> {
    let loader = &sd_loader::LAYOUT.stage;
    require(
        image::word(bytes, STACK_LOAD)? == 0xe59fd00c
            && image::word(bytes, STACK_LITERAL)? == loader.stack_top(),
        "EXR SD loader stack load differs",
    )?;
    require(
        loader.sram_end() + 0x400 <= STACK_TOP as usize,
        "EXR SD loader leaves no stack below the SRAM end",
    )?;
    image::put(bytes, STACK_LITERAL, STACK_TOP)
}
/// The compiled stage's per-byte loop at 0xd8, a bitwise CRC32 of each chunk.
const CHECK_LOOP: usize = 0xd8;
const CRC32_LOOP: [u32; 12] = [
    0xe7d72000, 0xe0244002, 0xe3a02008, 0xe59f1074, 0xe7a0c054, 0xe2522001, 0xe00c1001, 0xe02140a4,
    0x1afffff9, 0xe2800001, 0xe1500003, 0x3afffff3,
];
/// `ldr r2, [r7, r0]; add r4, r2, r4, ror #31; add r0, r0, #4; b 0x100`: one
/// rotate-and-add per word, which `word_checksum` mirrors. The bitwise CRC32
/// took about 50 of the 65 seconds an X-E1 2.71 card start took at the stage's
/// early clock; with no check at all the start took about 15 seconds. The SD bus
/// carries its own CRC on every block, so this only catches what reaches RAM
/// wrong.
const WORD_LOOP: [u32; 4] = [0xe7972000, 0xe0824fe4, 0xe2800004, 0xea000005];
fn word_checksum_loop(bytes: &mut [u8]) -> Result<()> {
    for (i, expected) in CRC32_LOOP.iter().enumerate() {
        require(
            image::word(bytes, CHECK_LOOP + i * 4)? == *expected,
            "EXR SD loader checksum loop differs",
        )?;
    }
    for (i, value) in WORD_LOOP.iter().enumerate() {
        image::put(bytes, CHECK_LOOP + i * 4, *value)?;
    }
    Ok(())
}
/// The stage starts from all ones, adds each little-endian word to the running
/// value rotated left by one, and compares the complement.
pub(crate) fn word_checksum(ram: &[u8]) -> u32 {
    !ram.chunks_exact(4).fold(u32::MAX, |sum, word| {
        sum.rotate_left(1)
            .wrapping_add(u32::from_le_bytes([word[0], word[1], word[2], word[3]]))
    })
}
pub fn package(
    api: &Exr,
    header: &Packaging,
    inverted: &[u8],
    plan: &Plan,
    mut ram: Vec<u8>,
) -> Result<Vec<File>> {
    require(
        plan.entry == 0 && header.entry == 0 && header.load_address == 0,
        "EXR handoff differs",
    )?;
    let system = header.header(inverted)?;
    require(system.len() == 512, "EXR requires a 512-byte FFSYS header")?;
    require(
        header.header_filename == "ffsys.bin" && header.image_filename == "ffboot.bin",
        "EXR ROM filenames differ",
    )?;
    let storage = api
        .firmware_transport
        .as_ref()
        .map(|transport| transport.install(api, inverted, plan, &mut ram))
        .transpose()?;
    if let Some(storage) = storage {
        ram.resize((ram.len() + 3) & !3, 0);
        ram.extend_from_slice(&storage);
    }
    ram.resize((ram.len() + 3) & !3, 0);
    let files = vec![
        File::new("ffsys.bin", system)?,
        File::new("ffboot.bin", stage(api, &ram)?)?,
        File::new("ffuser.bin", ram)?,
    ];
    Ok(files)
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn word_checksum_rotates_and_adds_each_word() {
        assert_eq!(word_checksum(&[]), 0);
        // !(rotl(!0, 1) + 1) = !(0xffffffff + 1) = !0
        assert_eq!(word_checksum(&[1, 0, 0, 0]), u32::MAX);
        assert_eq!(
            word_checksum(&[1, 0, 0, 0, 2, 0, 0, 0]),
            !(0u32.rotate_left(1) + 2)
        );
    }
    #[test]
    fn stage_configuration_uses_full_payload_size_and_crc_and_u16_boot_extent() {
        let api = Exr {
            open: 0x80001a74,
            read: 0x80001b38,
            filesystem: 0xfff00000,
            firmware_transport: None,
        };
        let payload = vec![0x35; 70004];
        let bytes = stage(&api, &payload).unwrap();
        assert!(bytes.len() < 0x10000);
        let config = sd_loader::LAYOUT.stage.config;
        assert_eq!(image::word(&bytes, config + 12).unwrap(), 70004);
        assert_eq!(
            image::word(&bytes, config + 16).unwrap(),
            word_checksum(&payload)
        );
        assert_eq!(image::word(&bytes, CHECK_LOOP).unwrap(), WORD_LOOP[0]);
        assert!(stage(&api, &payload[..70001]).is_err());
        assert_eq!(image::word(&bytes, STACK_LITERAL).unwrap(), STACK_TOP);
        assert!(stage(&api, &[]).is_err());
        assert!(stage(&Exr { read: 0, ..api }, &payload).is_err());
    }
}
