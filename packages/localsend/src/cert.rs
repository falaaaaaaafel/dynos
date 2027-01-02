//! Who this computer is for others: a certificate that it makes for itself once. Its SHA-256 is its fingerprint, and the fingerprint is
//! what others know it by. Both sides of a connection show theirs; whoever does not have the fingerprint that was announced is cut off.

use rustls::client::danger::{HandshakeSignatureValid, ServerCertVerified, ServerCertVerifier};
use rustls::crypto::{CryptoProvider, WebPkiSupportedAlgorithms, ring as ours, verify_tls12_signature, verify_tls13_signature};
use rustls::pki_types::pem::PemObject;
use rustls::pki_types::{CertificateDer, PrivateKeyDer, PrivatePkcs8KeyDer, ServerName, UnixTime};
use rustls::server::danger::{ClientCertVerified, ClientCertVerifier};
use rustls::{CertificateError, ClientConfig, DigitallySignedStruct, DistinguishedName, Error, ServerConfig, SignatureScheme};
use std::io::{self, Write};
use std::os::unix::fs::OpenOptionsExt;
use std::path::Path;
use std::sync::Arc;

/// What is sent here is gone in a moment and worth nothing to somebody with the computers of a later time: without the large library
/// that has keys against those.
#[allow(deprecated)]
pub fn provider() -> CryptoProvider {
    ours::default_provider()
}

pub struct Identity {
    cert: CertificateDer<'static>,
    key: PrivateKeyDer<'static>,
    pub fingerprint: String,
}

pub fn fingerprint(cert: &[u8]) -> String {
    crate::wire::hex(ring::digest::digest(&ring::digest::SHA256, cert).as_ref())
}

impl Identity {
    pub fn new() -> Identity {
        let key = rcgen::KeyPair::generate().expect("a key can be made");
        let mut about = rcgen::CertificateParams::default();
        about.distinguished_name = rcgen::DistinguishedName::new();
        // The name that LocalSend uses everywhere: it says nothing about this computer.
        about.distinguished_name.push(rcgen::DnType::CommonName, "LocalSend User");
        let cert = about.self_signed(&key).expect("a certificate can be made").der().clone();
        Identity { fingerprint: fingerprint(&cert), cert, key: PrivatePkcs8KeyDer::from(key.serialize_der()).into() }
    }

    /// The one that is kept in `folder`. It is made when there is none, or what is there cannot be read.
    pub fn kept(folder: &Path) -> io::Result<Identity> {
        let at = folder.join("identity.pem");
        if let Some(identity) = Self::read(&at) {
            return Ok(identity);
        }
        std::fs::create_dir_all(folder)?;
        let made = Identity::new();
        let part = folder.join(format!(".identity-{}", crate::wire::secret()));
        let mut file = std::fs::OpenOptions::new().write(true).create_new(true).mode(0o600).open(&part)?;
        for (what, bytes) in [("CERTIFICATE", &made.cert[..]), ("PRIVATE KEY", made.key.secret_der())] {
            writeln!(file, "-----BEGIN {what}-----\n{}\n-----END {what}-----", base64(bytes))?;
        }
        file.sync_all()?;
        // Two that start at once: the first one counts.
        let first = std::fs::hard_link(&part, &at).is_ok();
        let kept = if first { Some(made) } else { Self::read(&at) };
        match kept {
            Some(kept) => std::fs::remove_file(&part).map(|_| kept),
            None => std::fs::rename(&part, &at).and_then(|_| Self::read(&at).ok_or_else(|| io::Error::other("the certificate cannot be read"))),
        }
    }

    fn read(at: &Path) -> Option<Identity> {
        let text = std::fs::read(at).ok()?;
        let cert = CertificateDer::from_pem_slice(&text).ok()?;
        let key = PrivateKeyDer::from_pem_slice(&text).ok()?;
        ours::sign::any_supported_type(&key).ok()?;
        Some(Identity { fingerprint: fingerprint(&cert), cert, key })
    }

    fn both(&self) -> (Vec<CertificateDer<'static>>, PrivateKeyDer<'static>) {
        (vec![self.cert.clone()], self.key.clone_key())
    }

    /// Others may come without a certificate (older versions do). Of one that is shown the key must be theirs.
    pub fn server(&self) -> Arc<ServerConfig> {
        let (cert, key) = self.both();
        let config = ServerConfig::builder_with_provider(Arc::new(provider()))
            .with_protocol_versions(&[&rustls::version::TLS13])
            .expect("TLS 1.3 is there")
            .with_client_cert_verifier(Arc::new(Anyone(None, provider().signature_verification_algorithms)))
            .with_single_cert(cert, key)
            .expect("the certificate fits its key");
        Arc::new(config)
    }

    /// `expected`: the fingerprint of the one that is called. None: whoever answers says who it is.
    pub fn client(&self, expected: Option<&str>) -> Arc<ClientConfig> {
        let (cert, key) = self.both();
        let provider = provider();
        let trust = Anyone(expected.map(str::to_ascii_uppercase), provider.signature_verification_algorithms);
        let mut config = ClientConfig::builder_with_provider(Arc::new(provider))
            .with_protocol_versions(&[&rustls::version::TLS13])
            .expect("TLS 1.3 is there")
            .dangerous()
            .with_custom_certificate_verifier(Arc::new(trust))
            .with_client_auth_cert(cert, key)
            .expect("the certificate fits its key");
        config.enable_sni = false;
        Arc::new(config)
    }
}

fn base64(bytes: &[u8]) -> String {
    const SIGNS: &[u8; 64] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    let all: Vec<u8> = bytes
        .chunks(3)
        .flat_map(|part| {
            let n = part.iter().fold(0u32, |n, b| n << 8 | u32::from(*b)) << (8 * (3 - part.len()));
            (0..4).map(move |i| if i <= part.len() { SIGNS[(n >> (18 - 6 * i) & 63) as usize] } else { b'=' })
        })
        .collect();
    all.chunks(64).map(|line| std::str::from_utf8(line).unwrap_or("")).collect::<Vec<_>>().join("\n")
}

/// No authority stands behind these certificates. What counts is that the other side has the key of the one it shows, and that its
/// fingerprint is the announced one.
#[derive(Debug)]
struct Anyone(Option<String>, WebPkiSupportedAlgorithms);

impl ServerCertVerifier for Anyone {
    fn verify_server_cert(&self, cert: &CertificateDer<'_>, _: &[CertificateDer<'_>], _: &ServerName<'_>, _: &[u8], _: UnixTime) -> Result<ServerCertVerified, Error> {
        match &self.0 {
            Some(expected) if *expected != fingerprint(cert) => Err(Error::InvalidCertificate(CertificateError::ApplicationVerificationFailure)),
            _ => Ok(ServerCertVerified::assertion()),
        }
    }
    fn verify_tls12_signature(&self, message: &[u8], cert: &CertificateDer<'_>, signed: &DigitallySignedStruct) -> Result<HandshakeSignatureValid, Error> {
        verify_tls12_signature(message, cert, signed, &self.1)
    }
    fn verify_tls13_signature(&self, message: &[u8], cert: &CertificateDer<'_>, signed: &DigitallySignedStruct) -> Result<HandshakeSignatureValid, Error> {
        verify_tls13_signature(message, cert, signed, &self.1)
    }
    fn supported_verify_schemes(&self) -> Vec<SignatureScheme> {
        self.1.supported_schemes()
    }
}

impl ClientCertVerifier for Anyone {
    fn client_auth_mandatory(&self) -> bool {
        false
    }
    fn root_hint_subjects(&self) -> &[DistinguishedName] {
        &[]
    }
    fn verify_client_cert(&self, _: &CertificateDer<'_>, _: &[CertificateDer<'_>], _: UnixTime) -> Result<ClientCertVerified, Error> {
        Ok(ClientCertVerified::assertion())
    }
    fn verify_tls12_signature(&self, message: &[u8], cert: &CertificateDer<'_>, signed: &DigitallySignedStruct) -> Result<HandshakeSignatureValid, Error> {
        verify_tls12_signature(message, cert, signed, &self.1)
    }
    fn verify_tls13_signature(&self, message: &[u8], cert: &CertificateDer<'_>, signed: &DigitallySignedStruct) -> Result<HandshakeSignatureValid, Error> {
        verify_tls13_signature(message, cert, signed, &self.1)
    }
    fn supported_verify_schemes(&self) -> Vec<SignatureScheme> {
        self.1.supported_schemes()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::os::unix::fs::PermissionsExt;

    #[test]
    fn made_once_and_kept() {
        let folder = crate::testing::Folder::new();
        let first = Identity::kept(folder.path()).unwrap();
        assert_eq!(first.fingerprint.len(), 64);
        assert_eq!(first.fingerprint, Identity::kept(folder.path()).unwrap().fingerprint);
        let at = folder.path().join("identity.pem");
        assert_eq!(std::fs::metadata(&at).unwrap().permissions().mode() & 0o777, 0o600);
        // Half a file, as after a loss of power: a new one
        let text = std::fs::read(&at).unwrap();
        std::fs::write(&at, &text[..text.len() / 2]).unwrap();
        assert_ne!(first.fingerprint, Identity::kept(folder.path()).unwrap().fingerprint);
        assert_eq!(std::fs::read_dir(folder.path()).unwrap().count(), 1);
    }

    #[test]
    fn many_at_once_agree() {
        let folder = crate::testing::Folder::new();
        let all: Vec<String> = std::thread::scope(|s| (0..8).map(|_| s.spawn(|| Identity::kept(folder.path()).unwrap().fingerprint)).collect::<Vec<_>>().into_iter().map(|t| t.join().unwrap()).collect());
        assert!(all.iter().all(|one| *one == all[0]), "{all:?}");
    }
}
