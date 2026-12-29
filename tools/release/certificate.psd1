# The Windows certificate that releases are signed with. Nothing here is secret: Windows shows it to anyone who looks at a signed file.
# While Serial is empty there is no certificate, and a release stops before it publishes anything. See docs/RELEASING.md.
@{
    Serial    = ''   # as Certum shows it, in hexadecimal
    Publisher = ''   # the certificate's common name (CN), exactly
}
