// keyinfo_test —— security.key.info / security.kdf 经 box_invoke 的功能测试
// PEM 夹具由 OpenSSL 4.1.0 生成（rsa_cert 10 年自签 + SAN 四类）。
#include "box/box.h"
#include "support/json.hpp"

#include <gtest/gtest.h>
#include <string>

namespace j = box::json;

namespace {

const char* k_rsa_cert = R"pem(-----BEGIN CERTIFICATE-----
MIIDmTCCAoGgAwIBAgIUdph/iBEdNLJfmIC1V16pdec7fzUwDQYJKoZIhvcNAQEL
BQAwPTEcMBoGA1UEAwwTYm94dGVzdC5leGFtcGxlLmNvbTEQMA4GA1UECgwHQm94
VGVzdDELMAkGA1UEBhMCQ04wHhcNMjYxMjE3MDgyMjAxWhcNMzYxMjE0MDgyMjAx
WjA9MRwwGgYDVQQDDBNib3h0ZXN0LmV4YW1wbGUuY29tMRAwDgYDVQQKDAdCb3hU
ZXN0MQswCQYDVQQGEwJDTjCCASIwDQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEB
ALTW+RN4H0dcNamg24qBl5p1edTAvl/eCFuJJvgrRxoKAES/GJ5T+uSNXYh4uVw8
TGiamoj40LArBxJcZ6SyeIcxIPTXBoVdQQFUAk4vaTz7p4yc/VQY8zRS+z5KM5b4
RxRirV7EhptjpJFhYTtwjXyhAvQTReQLmlrZbgw6AWpfD6J8ErXcAqfP+SJSWAK3
cD6FwjOWonQ9ZCHlv7iPA2rq/ymcbAZRVIoGAtPuDE3TnehZ5UVUWtyLkG6OPAYL
RBNP6139d3gASyM/fM3Cax6P6U2+T7CfA7+3cC70lGEfS+MAJmXND8K17fFUngi0
RnKA0bB1D137XFouNiceh4UCAwEAAaOBkDCBjTAdBgNVHQ4EFgQUM2CyWxYsm3vB
WF4SSEEx0iXUFmwwDwYDVR0TAQH/BAUwAwEB/zBbBgNVHREEVDBSghNib3h0ZXN0
LmV4YW1wbGUuY29thwQKAAABgRh0ZXN0QGJveHRlc3QuZXhhbXBsZS5jb22GG2h0
dHBzOi8vYm94dGVzdC5leGFtcGxlLmNvbTANBgkqhkiG9w0BAQsFAAOCAQEAe7dv
0oijJDX/+tOJwJPANxKW+qgks7tOUiEH6U64FGXzNfNYhZvNydPTdNQRKzOkejvm
NAwI8uCgVinWL6FEmOet/8p/oXQv9mIv4dyJZ8mkMN8LRTkiqwfqu8vOIs0MkqYJ
akaUpQAvb0zsRRxjuLA10KKVDcNok05sD4WsOAVmzDo4ws3wQQ1tA+2C917EBRC9
BCyZW362v3hW6uly2i8JFAOGghtOplN/MplECGpg9L+moe9ZFFPvamzV9RNnmE8P
fFoN0F/VnoQBvCk0FVUrRZR+AcBEtiUzR4dDblD+pXyPzrPNvG7rugaCtKC3wK1t
GvDSdbKRrHXLV/0LIQ==
-----END CERTIFICATE-----)pem";

const char* k_rsa_spki = R"pem(-----BEGIN PUBLIC KEY-----
MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEAtNb5E3gfR1w1qaDbioGX
mnV51MC+X94IW4km+CtHGgoARL8YnlP65I1diHi5XDxMaJqaiPjQsCsHElxnpLJ4
hzEg9NcGhV1BAVQCTi9pPPunjJz9VBjzNFL7PkozlvhHFGKtXsSGm2OkkWFhO3CN
fKEC9BNF5AuaWtluDDoBal8PonwStdwCp8/5IlJYArdwPoXCM5aidD1kIeW/uI8D
aur/KZxsBlFUigYC0+4MTdOd6FnlRVRa3IuQbo48BgtEE0/rXf13eABLIz98zcJr
Ho/pTb5PsJ8Dv7dwLvSUYR9L4wAmZc0PwrXt8VSeCLRGcoDRsHUPXftcWi42Jx6H
hQIDAQAB
-----END PUBLIC KEY-----)pem";

const char* k_rsa_pkcs1 = R"pem(-----BEGIN RSA PRIVATE KEY-----
MIIEpAIBAAKCAQEAtNb5E3gfR1w1qaDbioGXmnV51MC+X94IW4km+CtHGgoARL8Y
nlP65I1diHi5XDxMaJqaiPjQsCsHElxnpLJ4hzEg9NcGhV1BAVQCTi9pPPunjJz9
VBjzNFL7PkozlvhHFGKtXsSGm2OkkWFhO3CNfKEC9BNF5AuaWtluDDoBal8PonwS
tdwCp8/5IlJYArdwPoXCM5aidD1kIeW/uI8Daur/KZxsBlFUigYC0+4MTdOd6Fnl
RVRa3IuQbo48BgtEE0/rXf13eABLIz98zcJrHo/pTb5PsJ8Dv7dwLvSUYR9L4wAm
Zc0PwrXt8VSeCLRGcoDRsHUPXftcWi42Jx6HhQIDAQABAoIBAAOU3i21ZY3rBjAk
ttXX0alUmjKBt0Zq4EXFR9ZBDM5mWgi8s5nMmSw8EoG+d8w+KsBTbENFv7VrTjD1
T3S4iQ8x1h82KKIKLaJFPIe5m0q88hfestDNV7KlRkNhmaYOvkoA7nwraLKFa3RH
pNunjfUTVl2XZtpFr6WvyhNlGLNxoM17tuCEk5amJKdwPNAcJtFX9OrsSx5M9v/h
HnrPUuDHM1OXQv2/b10WLHxBDmuvmtlWuRS2Bo3xuMrSZD68EmVr8nqWrfMhGzpS
lUU/NHyW+XsmfOtFwk9p10fjq7x9wp8jxOUtLjcloIgRrgOCiglHHmHfnBcfnbyg
GmIGMuECgYEA5vlDx3X+WH+vOTxlrXyqVvpfg+VDPXJ/EHF1BS5PptAykZOth8Nu
PtGYCGIY+nvpGaYIP26np0T9iwY12xWkrcLkU+cybxhT7+Ja1MgGUHSW8oN7640S
XpgRxsy2/gldg5YIR5uVzQh11lqffPJCk8XiwGpX4GqSDSweW/10HxUCgYEAyG8Y
brSnt+H70zqV/HowM9uY79b50Ma8gGb7vkZLZpbiwkIFFQekVWwscBKfg16jF+Py
TSHl7XM6LVtPOuAA80Ztmf5+ix1LDMlabl/G00LYU2uaNYgMrZoVm2pax6n8bZob
qUdWKHCbFIUROI6RGAH2SfQA80cPc8OPgWHzYrECgYAtvgHJV7nWZvsZt7dfQ0gs
z4rpARdu7OTzKbUGIKTPoX3STM/aCj8kG7gjOOI/gRip5rLNdSmou8YGqWUzDTc+
3lD/uNLJI6VD5a0dZLuzZVOblaSOArM3nqAuoc4/wzUM4UKkg9CH+Xv0xp+9S/EZ
eOAuQSFEJXblOu6MQ0ai/QKBgQDE9a7rsukRYKeHFY4n8aaGfyfVn8oTaAf6obiG
bStRH7qrLBc0aDMLomY0p4hKnufj5SLIuyPn55Bm29CKyW8FoNK5PgX6DIoggYk0
5zdJiOltaFK8gfn7amwLMkMM67Tbu1GtUiWPTcCHNJAMpMRd9Cei2n1Iky7TEnxl
pux1sQKBgQCcRvB1vUlcIdsECO9OaM79QUEAnqSkw9xLf0le/mvdRTcT0l6F7k+J
iu9dVqz6O7RJdxRR1q8pXltbSGhMn4L4J3iMEOIxoSP5OdZsrqm3NdblXWiI0/3t
LtquxK1kY/h7kRDj4CcevPj+7jWkTluE979iycJtQKKactd2pczH7w==
-----END RSA PRIVATE KEY-----)pem";

const char* k_ec_sec1 = R"pem(-----BEGIN EC PRIVATE KEY-----
MHcCAQEEIJWXY3drb3w+tb/qWaJIw909LkYk6N/CB2UJYAI5RiZnoAoGCCqGSM49
AwEHoUQDQgAEdLpDvUIO8qi43L4dce1b8WFEsglJptmui0DTQVhj0xSICCDIl730
lbSTeniu+Ikluzu1NQnSmGzNFvrdsZPCUg==
-----END EC PRIVATE KEY-----)pem";

const char* k_ec_pkcs8 = R"pem(-----BEGIN PRIVATE KEY-----
MIGHAgEAMBMGByqGSM49AgEGCCqGSM49AwEHBG0wawIBAQQglZdjd2tvfD61v+pZ
okjD3T0uRiTo38IHZQlgAjlGJmehRANCAAR0ukO9Qg7yqLjcvh1x7VvxYUSyCUmm
2a6LQNNBWGPTFIgIIMiXvfSVtJN6eK74iSW7O7U1CdKYbM0W+t2xk8JS
-----END PRIVATE KEY-----)pem";

const char* k_ec_spki = R"pem(-----BEGIN PUBLIC KEY-----
MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEdLpDvUIO8qi43L4dce1b8WFEsglJ
ptmui0DTQVhj0xSICCDIl730lbSTeniu+Ikluzu1NQnSmGzNFvrdsZPCUg==
-----END PUBLIC KEY-----)pem";

std::string invoke_req(const std::string& pem) {
    // PEM 含换行与引号不需要转义（无引号字符），构造 {"text":"..."} JSON
    std::string out = "{\"text\":\"";
    for (char c : pem) {
        if (c == '\n') out += "\\n";
        else out += c;
    }
    out += "\"}";
    return out;
}

class KeyInfoTest : public ::testing::Test {
protected:
    void SetUp() override {
        rt_ = box_runtime_create();
        ASSERT_NE(rt_, nullptr);
    }
    void TearDown() override { box_runtime_destroy(rt_); }

    j::Value invoke_ok(const char* module, const char* request) {
        char* r = box_invoke(rt_, module, request);
        EXPECT_NE(r, nullptr) << (r ? "" : box_last_error(rt_));
        if (!r) return j::Value();
        std::string err;
        j::Value v = j::Value::parse(r, &err);
        box_free(r);
        EXPECT_TRUE(err.empty()) << "bad json: " << err;
        EXPECT_TRUE(v.find("ok") && v.find("ok")->as_bool())
            << "module reported failure: "
            << (v.find("error") ? v.find("error")->as_string() : "");
        return v;
    }

    std::string invoke_bad(const char* module, const char* request) {
        char* r = box_invoke(rt_, module, request);
        EXPECT_NE(r, nullptr);
        if (!r) return "";
        std::string err;
        j::Value v = j::Value::parse(r, &err);
        box_free(r);
        EXPECT_TRUE(v.find("ok") && !v.find("ok")->as_bool());
        return v.find("error") ? v.find("error")->as_string() : "";
    }

    box_runtime* rt_ = nullptr;
};

} // namespace

TEST_F(KeyInfoTest, X509CertificateFields) {
    const std::string req = invoke_req(k_rsa_cert);
    j::Value v = invoke_ok("security.key.info", req.c_str());
    EXPECT_EQ(v.find("kind")->as_string(), "x509");
    EXPECT_EQ(v.find("version")->as_number(), 3);
    EXPECT_NE(v.find("subject")->as_string().find("CN=boxtest.example.com"),
              std::string::npos);
    EXPECT_NE(v.find("issuer")->as_string().find("O=BoxTest"), std::string::npos);
    EXPECT_EQ(v.find("signatureAlgorithm")->as_string(), "sha256WithRSAEncryption");
    EXPECT_EQ(v.find("public_key")->find("bits")->as_number(), 2048);
    EXPECT_NE(v.find("public_key")->find("algorithm")->as_string().find("rsa"),
              std::string::npos);
    EXPECT_EQ(v.find("expired")->as_bool(), false);
    EXPECT_NE(v.find("validFrom")->as_string().find("2026-12-17T"), std::string::npos);
    EXPECT_EQ(v.find("fingerprint")->as_string().size(), size_t(64));
    // SAN：dns + ip + email + uri
    const j::Value& san = *v.find("san");
    EXPECT_EQ(san.items().size(), size_t(4));
    bool has_dns = false, has_ip = false, has_email = false, has_uri = false;
    for (const auto& s : san.items()) {
        const std::string& t = s.as_string();
        if (t.rfind("dns:", 0) == 0) has_dns = true;
        if (t.rfind("ip:", 0) == 0) has_ip = true;
        if (t.rfind("email:", 0) == 0) has_email = true;
        if (t.rfind("uri:", 0) == 0) has_uri = true;
    }
    EXPECT_TRUE(has_dns);
    EXPECT_TRUE(has_ip);
    EXPECT_TRUE(has_email);
    EXPECT_TRUE(has_uri);
}

TEST_F(KeyInfoTest, SpkiRsa) {
    const std::string req = invoke_req(k_rsa_spki);
    j::Value v = invoke_ok("security.key.info", req.c_str());
    EXPECT_EQ(v.find("kind")->as_string(), "spki");
    EXPECT_EQ(v.find("public_key")->find("algorithm")->as_string(), "rsaEncryption");
    EXPECT_EQ(v.find("public_key")->find("bits")->as_number(), 2048);
    EXPECT_EQ(v.find("publicKey")->as_string(), "RSA 2048 位");
    EXPECT_EQ(v.find("fingerprint")->as_string().size(), size_t(64));
}

TEST_F(KeyInfoTest, Pkcs1Rsa) {
    const std::string req = invoke_req(k_rsa_pkcs1);
    j::Value v = invoke_ok("security.key.info", req.c_str());
    EXPECT_EQ(v.find("kind")->as_string(), "pkcs1");
    EXPECT_EQ(v.find("algorithm")->as_string(), "rsaEncryption");
    EXPECT_EQ(v.find("bits")->as_number(), 2048);
}

TEST_F(KeyInfoTest, Sec1EcCurve) {
    const std::string req = invoke_req(k_ec_sec1);
    j::Value v = invoke_ok("security.key.info", req.c_str());
    EXPECT_EQ(v.find("kind")->as_string(), "sec1");
    EXPECT_EQ(v.find("curve")->as_string(), "prime256v1");
    EXPECT_EQ(v.find("bits")->as_number(), 256);
}

TEST_F(KeyInfoTest, Pkcs8Ec) {
    const std::string req = invoke_req(k_ec_pkcs8);
    j::Value v = invoke_ok("security.key.info", req.c_str());
    EXPECT_EQ(v.find("kind")->as_string(), "pkcs8");
    EXPECT_EQ(v.find("algorithm")->as_string(), "ecPublicKey");
    EXPECT_EQ(v.find("curve")->as_string(), "prime256v1");
}

TEST_F(KeyInfoTest, SpkiEcCurve) {
    const std::string req = invoke_req(k_ec_spki);
    j::Value v = invoke_ok("security.key.info", req.c_str());
    EXPECT_EQ(v.find("kind")->as_string(), "spki");
    EXPECT_EQ(v.find("public_key")->find("curve")->as_string(), "prime256v1");
    EXPECT_EQ(v.find("publicKey")->as_string(), "EC prime256v1");
}

TEST_F(KeyInfoTest, HexDerPath) {
    // 裸 hex DER：与 PEM 路径同一指纹
    const std::string req = invoke_req(k_ec_spki);
    j::Value v = invoke_ok("security.key.info", req.c_str());
    const std::string fp_pem = v.find("fingerprint")->as_string();

    const std::string body(k_ec_spki);
    const size_t begin = body.find("-----\n") + 6;
    const size_t end = body.find("-----END");
    std::string b64;
    for (size_t i = begin; i < end; i++) {
        const char c = body[i];
        if (c == '\n' || c == '\r') continue;
        b64 += c;
    }
    const auto b64d = [](const std::string& in) {
        static const std::string k_tab =
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string out;
        uint32_t buf = 0;
        int bits = 0;
        for (char c : in) {
            if (c == '=') break;
            const size_t v = k_tab.find(c);
            if (v == std::string::npos) continue;
            buf = (buf << 6) | uint32_t(v);
            bits += 6;
            if (bits >= 8) {
                bits -= 8;
                out.push_back(char((buf >> bits) & 0xFF));
            }
        }
        return out;
    };
    const std::string der = b64d(b64);
    std::string hex;
    const char* k_hexd = "0123456789abcdef";
    for (unsigned char c : der) {
        hex += k_hexd[c >> 4];
        hex += k_hexd[c & 0xF];
    }
    const std::string req2 = "{\"text\":\"" + hex + "\"}";
    j::Value v2 = invoke_ok("security.key.info", req2.c_str());
    EXPECT_EQ(v2.find("kind")->as_string(), "spki");
    EXPECT_EQ(v2.find("fingerprint")->as_string(), fp_pem);
}

TEST_F(KeyInfoTest, RejectsBadInput) {
    EXPECT_NE(invoke_bad("security.key.info", R"({"text":"hello world"})")
                  .find("PEM"),
              std::string::npos);
    // 截断的 PEM
    EXPECT_FALSE(invoke_bad("security.key.info",
                            R"({"text":"-----BEGIN PUBLIC KEY-----\nMIIB\n"})")
                     .empty());
    // 空 text 由参数校验兜底（走 BOX_ERR_ARGS 路径，返回 null）
    char* r = box_invoke(rt_, "security.key.info", R"({"text":""})");
    EXPECT_EQ(r, nullptr);
    if (r) box_free(r);
}

/* ---- security.kdf ---- */

TEST_F(KeyInfoTest, KdfRfcVector) {
    // RFC 7914 §11：PBKDF2-HMAC-SHA-256(P="password", S="salt", c=1, dkLen=32)
    j::Value v = invoke_ok(
        "security.kdf",
        R"({"pass":"password","salt":"salt","iterations":1,"dk_len":32,"format":"hex"})");
    EXPECT_EQ(v.find("key")->as_string(),
              "120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b");
}

TEST_F(KeyInfoTest, KdfRfcVectorC2) {
    // python 实算：pbkdf2_hmac('sha256', b'passwd', b'salt', 4096, 32)
    j::Value v = invoke_ok(
        "security.kdf",
        R"({"pass":"passwd","salt":"salt","iterations":4096,"dk_len":32,"format":"base64"})");
    EXPECT_EQ(v.find("key")->as_string(), "IZQ/1behCQXDj61gFX/0mOHoHfHgMlQyVoKnTco7K+g=");
}

TEST_F(KeyInfoTest, KdfBounds) {
    EXPECT_NE(invoke_bad("security.kdf",
                         R"({"pass":"p","iterations":0})")
                  .find("iterations"),
              std::string::npos);
    EXPECT_NE(invoke_bad("security.kdf", R"({"pass":"p","dk_len":1024})").find("dk_len"),
              std::string::npos);
    EXPECT_NE(invoke_bad("security.kdf", R"({"pass":"p","format":"raw"})").find("format"),
              std::string::npos);
}
