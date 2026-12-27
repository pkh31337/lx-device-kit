// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "lx_release.h"
#include "lx_device.h"
#include "psa/crypto.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { IMAGE=20317 };
static uint8_t image[IMAGE],manifest[LX_RELEASE_SIGNED],rid[32];
static lx_release_target local;
static void le(uint8_t *p,uint32_t v) {
    for (int i=0;i<4;i++) p[i]=(uint8_t)(v>>(8*i));
}

static void hash(const uint8_t *p,size_t n,uint8_t *out) {
    size_t bytes;
    assert(psa_hash_compute(PSA_ALG_SHA_256,p,n,out,32,&bytes)==PSA_SUCCESS && bytes==32);
}
static void make(void) {
    local=(lx_release_target){
        .maker={3,1,4,1,5},.project="demo_board",.board={2,7,1,8,2,8},
        .running_hash={0xab},.release=11,.running_size=IMAGE-12,.capacity=IMAGE+42,
        .layout=6,.boot_api=5,.boot=LX_BOOT_HEALTHY
    };
    psa_key_attributes_t key=PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_usage_flags(&key,PSA_KEY_USAGE_SIGN_HASH);
    psa_set_key_type(&key,PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1));
    psa_set_key_bits(&key,256);
    psa_set_key_algorithm(&key,PSA_ALG_ECDSA(PSA_ALG_SHA_256));
    mbedtls_svc_key_id_t id;
    assert(psa_generate_key(&key,&id)==PSA_SUCCESS);
    psa_reset_key_attributes(&key);
    size_t n;
    assert(psa_export_public_key(id,local.public_key,65,&n)==PSA_SUCCESS && n==65);
    for (unsigned i=0;i<IMAGE;i++) image[i]=(uint8_t)(i*39+i/256);
    memcpy(manifest,"LXFW2",5);
    memcpy(manifest+8,local.maker,16);
    memcpy(manifest+24,local.project,32);
    memcpy(manifest+56,local.board,32);
    hash(local.public_key,65,manifest+88);
    le(manifest+120,6);le(manifest+124,4);le(manifest+128,12);le(manifest+132,IMAGE);
    hash(image,IMAGE,manifest+136);
    hash(manifest,LX_RELEASE_HEADER,rid);
    assert(psa_sign_hash(id,PSA_ALG_ECDSA(PSA_ALG_SHA_256),rid,32,manifest+168,64,&n)==PSA_SUCCESS && n==64);
    assert(psa_destroy_key(id)==PSA_SUCCESS);
}
