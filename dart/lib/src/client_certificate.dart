// SPDX-License-Identifier: Apache-2.0
// A self-issued client leaf for explicit fingerprint enrollment. Pointy Castle
// encodes DER and Basic Utils signs with the platform-independent P-256 key.
import 'dart:convert';
import 'dart:math';
import 'dart:typed_data';

import 'package:basic_utils/basic_utils.dart' show CryptoUtils;
import 'package:pointycastle/asn1.dart';
import 'package:pointycastle/api.dart' show AsymmetricKeyPair;
import 'package:pointycastle/ecc/api.dart' show ECPrivateKey, ECPublicKey;

String clientCertificate(AsymmetricKeyPair pair) {
  final key = pair.privateKey as ECPrivateKey;
  final pub = pair.publicKey as ECPublicKey;
  final random = Random.secure();
  final serial = BigInt.parse(
      '1' +
          List.generate(16,
                  (_) => random.nextInt(256).toRadixString(16).padLeft(2, '0'))
              .join(),
      radix: 16);
  final since = DateTime.now().toUtc().subtract(const Duration(days: 1));
  final until = since.add(const Duration(days: 3650));

  ASN1Object date(DateTime t) =>
      t.year < 2050 ? ASN1UtcTime(t) : ASN1GeneralizedTime(t);
  ASN1ObjectIdentifier oid(String id) =>
      ASN1ObjectIdentifier.fromIdentifierString(id);
  ASN1Sequence seq(List<ASN1Object> values) => ASN1Sequence(elements: values);
  ASN1Object explicit(int tag, ASN1Object value) =>
      ASN1Object(tag: tag)..valueBytes = value.encode();
  // RFC 5758 section 3.2. ECDSA with SHA-256 has absent parameters in BOTH
  // AlgorithmIdentifiers. A NULL here is rejected by strict X.509 parsers.
  ASN1Sequence algorithm() => seq([oid('1.2.840.10045.4.3.2')]);
  ASN1Sequence subject() => seq([
        ASN1Set(elements: [
          seq([
            oid('2.5.4.3'),
            ASN1UTF8String(utf8StringValue: 'lx-client.invalid')
          ])
        ])
      ]);
  ASN1Object extension(String id, ASN1Object value) => seq(
      [oid(id), ASN1Boolean(true), ASN1OctetString(octets: value.encode())]);
  final info = seq([
    explicit(0xa0, ASN1Integer(BigInt.two)),
    ASN1Integer(serial),
    algorithm(),
    subject(),
    seq([date(since), date(until)]),
    subject(),
    seq([
      seq([oid('1.2.840.10045.2.1'), oid('1.2.840.10045.3.1.7')]),
      ASN1BitString(stringValues: pub.Q!.getEncoded(false))
    ]),
    explicit(
        0xa3,
        seq([
          extension('2.5.29.19', seq([])),
          extension(
              '2.5.29.15', ASN1BitString(stringValues: [128])..unusedbits = 7)
        ])),
  ]);
  final signature =
      CryptoUtils.ecSign(key, info.encode(), algorithmName: 'SHA-256/ECDSA');
  final der = seq([
    info,
    algorithm(),
    ASN1BitString(
        stringValues: base64Decode(CryptoUtils.ecSignatureToBase64(signature)))
  ]).encode();
  final text = base64Encode(der);
  return [
    '-----BEGIN CERTIFICATE-----',
    for (int i = 0; i < text.length; i += 64)
      text.substring(i, min(text.length, i + 64)),
    '-----END CERTIFICATE-----'
  ].join('\n');
}

/// Constrain the already parsed TLS leaf to the same public profile as C and
/// Python. CertificateVerify (proof of possession) is checked by the TLS stack.
bool isKitLeaf(Uint8List raw) {
  if (raw.isEmpty || raw.length > 1536) return false;
  try {
    List<ASN1Object> fields(ASN1Object x) => (x as ASN1Sequence).elements!;
    String? oid(ASN1Object x) =>
        (x as ASN1ObjectIdentifier).objectIdentifierAsString;
    bool signature(ASN1Object x) =>
        oid(fields(x).single) == '1.2.840.10045.4.3.2';
    final reader = ASN1Parser(raw);
    final cert = fields(reader.nextObject());
    if (reader.hasNext() || cert.length != 3 || !signature(cert[1]))
      return false;
    final tbs = fields(cert[0]);
    // X.509 v3 has an explicit version before its serial.
    if (tbs.length < 7 || tbs[0].tag != 0xa0 || !signature(tbs[2]))
      return false;
    final key = fields(fields(tbs[6]).first);
    return key.length == 2 &&
        oid(key[0]) == '1.2.840.10045.2.1' &&
        oid(key[1]) == '1.2.840.10045.3.1.7';
  } catch (_) {
    return false;
  }
}
