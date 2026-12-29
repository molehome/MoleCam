# The Windows certificate that releases are signed with. Nothing here is secret: Windows shows it to anyone who looks at a signed file.
# It runs out on 29 December 2027. While Serial is empty, a release stops before it publishes anything. See docs/RELEASING.md.
@{
    Serial    = '0dc240fc44286872863dcd0665296235'   # as Certum shows it, in hexadecimal
    Publisher = 'Open Source Developer Oliver Bell'   # the certificate's common name (CN), exactly
}
