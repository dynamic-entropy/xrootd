//------------------------------------------------------------------------------
// Tests of the ownership of the GSI handshake variables, see gsiHSVars in
// src/XrdSecgsi/XrdSecProtocolgsi.hh
//------------------------------------------------------------------------------

#include <gtest/gtest.h>

#include "XrdCrypto/XrdCryptoCipher.hh"
#include "XrdSecgsi/XrdSecProtocolgsi.hh"
#include "XrdSut/XrdSutBucket.hh"

namespace {

// A cipher which counts its deletions
class CountingCipher : public XrdCryptoCipher
{
public:
   explicit CountingCipher(int &n) : deleted(n) {}
   ~CountingCipher() override { deleted++; }

private:
   int &deleted;
};

// A bucket which counts its deletions
class CountingBucket : public XrdSutBucket
{
public:
   explicit CountingBucket(int &n) : deleted(n) {}
   ~CountingBucket() override { deleted++; }

private:
   int &deleted;
};

} // namespace

// A client never uses the reference cipher, and a server may stop the
// handshake before the session key takes it. Each such login leaked it.
TEST(HSVarsTest, DeletesTheReferenceCipher)
{
   int deleted = 0;
   {
      gsiHSVars hs;
      hs.Rcip = new CountingCipher(deleted);
   }
   EXPECT_EQ(deleted, 1);
}

// A login which the server refuses before the client sends its certificate
// leaves the copy of the certificate in the handshake variables.
TEST(HSVarsTest, DeletesTheCertificateBucket)
{
   int deleted = 0;
   {
      gsiHSVars hs;
      hs.Cbck = new CountingBucket(deleted);
   }
   EXPECT_EQ(deleted, 1);
}
