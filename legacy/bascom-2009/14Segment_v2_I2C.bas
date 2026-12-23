$regfile = "m88def.dat"                                     ' specify the used micro
$crystal = 16000000                                         ' used crystal frequency
$hwstack = 96                                               ' default use 32 for the hardware stack
$swstack = 96                                               ' default use 10 for the SW stack
$framesize = 96
'$baud = 9600

Ddrd = &B11111111

Sr_clk Alias Portd.3                                        'SHIFTOUT CLK-Pin = CLOCK
Sr_set Alias Portd.2                                        'SHIFTOUT STROBE-Pin = Strobe, Latch out
Sr_pin Alias Portd.0                                        'SHIFTOUT DATA-Pin = Serial In
Sr_oe Alias Portd.1                                         'Output Enable

Cnt_clk Alias Portd.4
Cnt_rst Alias Portd.5

Declare Function Getcharacter(byval Char As String) As Integer

Config Timer1 = Timer , Prescale = 1

On Timer1 Displaymux
Timer1 = 30000
Enable Timer1

Config Twislave = &H70 , Btr = 20 , Bitrate = 400000
'Config Serialin = Buffered , Size = 255


Enable Interrupts

Dim Char0 As Integer , Char1 As Integer , Char2 As Integer , Char3 As Integer , Char4 As Integer , Char5 As Integer , Char6 As Integer , Char7 As Integer
Dim Char8 As Integer , Char9 As Integer

Dim Chara As Integer , Charb As Integer , Charc As Integer , Chard As Integer , Chare As Integer , Charf As Integer , Charg As Integer
Dim Charh As Integer , Chari As Integer , Charj As Integer , Chark As Integer , Charl As Integer , Charm As Integer , Charn As Integer
Dim Charo As Integer , Charp As Integer , Charq As Integer , Charr As Integer , Chars As Integer , Chart As Integer , Charu As Integer
Dim Charv As Integer , Charw As Integer , Charx As Integer , Chary As Integer , Charz As Integer

Dim Charae As Integer , Charoe As Integer , Charue As Integer


Dim Charminus As Integer , Charplus As Integer , Charslash As Integer , Charbackslash As Integer , Charcomma As Integer
Dim Charasterisk As Integer , Charquestion As Integer , Charpoint As Integer , Charspace As Integer , Charunderscore As Integer
Dim Chardoublepoint As Integer , Lamptest As Integer


Dim Displaydata(88) As Integer
Dim Currentdisplay As Byte
Dim Currentdisp As Byte
Dim Currentmodule As Byte
Dim Maxmodules As Byte
Dim Helper As Integer
Dim Zero As Integer

Dim Z As Byte , W As Byte , Y As Byte , V As Byte , U As Byte
Dim Strcharacter As String * 1 , Strchar As String * 1

Maxmodules = 11
Zero = 0
Currentdisp = 1


'Numbers
Char0 = &B0000100010111111
Char1 = &B0000000000000110
Char2 = &B0001000100011011
Char3 = &B0001000100001111
Char4 = &B0001000100100110
Char5 = &B0001001000101001
Char6 = &B0001000100111100
Char7 = &B0000000000100111
Char8 = &B0001000100111111
Char9 = &B0001000100100111

'Alphabet
Chara = &B0001000100110111
Charb = &B0000010101001111
Charc = &B0000000000111001
Chard = &B0000010001001111
Chare = &B0001000100111001
Charf = &B0001000000110001
Charg = &B0000000100111101
Charh = &B0001000100110110
Chari = &B0000010001000000
Charj = &B0000000000011110
Chark = &B0001001010110000
Charl = &B0000000000111000
Charm = &B0010000010110110
Charn = &B0010001000110110
Charo = &B0000000000111111
Charp = &B0001000100110011
Charq = &B0000001000111111
Charr = &B0001001100110011
Chars = &B0001000100101101
Chart = &B0000010001000001
Charu = &B0000000000111110
Charv = &B0000100010110000
Charw = &B0000101000110110
Charx = &B0010101010000000
Chary = &B0010010010000000
Charz = &B0000100010001001

Charae = &B0011000110110111
Charoe = &B0010000010111111
Charue = &B0010000010111110


'Characters
Charminus = &B0001000100000000
Charplus = &B0001010101000000
Charslash = &B0000100010000000
Charbackslash = &B0010001000000000
Charcomma = &B0000100000000000
Charasterisk = &B0011111111000000
Charquestion = &B0000010100000011
Charpoint = &B0100000000000000
Charspace = &B0000000000000000
Charunderscore = &B0000000000001000
Chardoublepoint = &B0000010001000000
Lamptest = &B0111111111111111


'Print "GO"



Dim Disp As Byte , Value1 As Byte
 Dim Dispaddress As Byte , Dispdata As Byte
 Dim Strvalue As String * 1



 Dispaddress = 0
 Dispdata = 0

 Dim Command As Byte



 'Displaydata(1) = Chara


Do
'(
     Command = Inkey()

     If Command > 0 Then

        'Print Command



        If Command = 27 Then
               Disp = 1
        Else
               Strvalue = Chr(command)

               Displaydata(disp) = Getcharacter(strvalue)

               Incr Disp

               If Disp > 80 Then Disp = 1
        End If

        'waitms 1
     End If
')


 'For U = 1 To 80
     'Displaydata(1) = Chara
 'Next



Loop


Dim Tempchar As String * 1
   Dim Dispchar As Integer


'Returns the integer-value of a given string character.
Function Getcharacter(byval Char As String) As Integer



   Tempchar = Ucase(char)

   Select Case Tempchar
       Case "0" : Dispchar = Char0
       Case "1" : Dispchar = Char1
       Case "2" : Dispchar = Char2
       Case "3" : Dispchar = Char3
       Case "4" : Dispchar = Char4
       Case "5" : Dispchar = Char5
       Case "6" : Dispchar = Char6
       Case "7" : Dispchar = Char7
       Case "8" : Dispchar = Char8
       Case "9" : Dispchar = Char9

       Case "A" : Dispchar = Chara
       Case "B" : Dispchar = Charb
       Case "C" : Dispchar = Charc
       Case "D" : Dispchar = Chard
       Case "E" : Dispchar = Chare
       Case "F" : Dispchar = Charf
       Case "G" : Dispchar = Charg
       Case "H" : Dispchar = Charh
       Case "I" : Dispchar = Chari
       Case "J" : Dispchar = Charj
       Case "K" : Dispchar = Chark
       Case "L" : Dispchar = Charl
       Case "M" : Dispchar = Charm
       Case "N" : Dispchar = Charn
       Case "O" : Dispchar = Charo
       Case "P" : Dispchar = Charp
       Case "Q" : Dispchar = Charq
       Case "R" : Dispchar = Charr
       Case "S" : Dispchar = Chars
       Case "T" : Dispchar = Chart
       Case "U" : Dispchar = Charu
       Case "V" : Dispchar = Charv
       Case "W" : Dispchar = Charw
       Case "X" : Dispchar = Charx
       Case "Y" : Dispchar = Chary
       Case "Z" : Dispchar = Charz

       Case "Ä" : Dispchar = Charae
       Case "Ü" : Dispchar = Charue
       Case "Ö" : Dispchar = Charoe
       Case "ß" : Dispchar = Chars

       Case "ä" : Dispchar = Charae
       Case "ü" : Dispchar = Charue
       Case "ö" : Dispchar = Charoe


       Case "+" : Dispchar = Charplus
       Case "-" : Dispchar = Charminus
       Case "/" : Dispchar = Charslash
       Case "\" : Dispchar = Charbackslash
       Case "," : Dispchar = Charcomma
       Case "*" : Dispchar = Charasterisk
       Case "?" : Dispchar = Charquestion
       Case "." : Dispchar = Charpoint
       Case " " : Dispchar = Charspace
       Case "_" : Dispchar = Charunderscore
       Case ":" : Dispchar = Chardoublepoint
       Case Else : Dispchar = Charspace
   End Select

   Getcharacter = Dispchar

End Function

End








 'A master can send or receive bytes.
'A master protocol can also send some bytes, then receive some bytes
'The master and slave must match.

'the following labels are called from the library
Twi_stop_rstart_received:
  'Print "Master sent stop or repeated start"
Return


Twi_addressed_goread:
  'Print "We were addressed and master will send data"
Return

'this label is called when the master sends data and the slave has received the byte
'the variable TWI holds the received value
Twi_gotdata:
   'Print "received : " ; Twi


   If Twi = 27 Then
      Disp = 1
   Elseif Twi = 36 Then
      Incr Disp

      If Disp > 80 Then Disp = 1
   Else
      Value1 = Twi
      Strvalue = Chr(value1)

      Displaydata(disp) = Getcharacter(strvalue)

      Incr Disp

      If Disp > 80 Then Disp = 1
   End If










'(


   If Twi = 0 And Dispaddress = 0 Then
      'Display
      Dispaddress = 1
   Elseif Dispaddress = 1 Then
      Disp = Twi
      Dispaddress = 0
   Else
      Value1 = Twi
      Strvalue = Chr(value1)

      Displaydata(disp) = Getcharacter(strvalue)

      Incr Disp

      If Disp > 80 Then Disp = 1

   End If
')






'(

   If Twi = 0 And Dispaddress = 0 Then
      'Display
      Dispaddress = 1
   Elseif Dispaddress = 1 Then
      Disp = Twi
      Dispaddress = 0

      'Print "Display: " ; Disp

   Else
      Value1 = Twi
      Strvalue = Chr(value1)

      'Print "Value: " ; Strvalue

      Displaydata(disp) = Getcharacter(strvalue)

   End If

')












Return

'this label is called when the master receives data and needs a byte
'the variable twi_btr is a byte variable that holds the index of the needed byte
'so when sending multiple bytes from an array, twi_btr can be used for the index
Twi_master_needs_byte:
  'Print "Master needs byte : " ; Twi_btr
  'Twi = 65                                                  ' twi must be filled with a value
Return


'when the mast has all bytes received this label will be called
Twi_master_need_nomore_byte:
  'Print "Master does not need anymore bytes"
Return

Twi_addressed_gowrite:
  'Print "The master has addressed the slave and will now continue to receive data from the slave."
Return









Displaymux:
Stop Timer1

 For Currentmodule = 1 To Maxmodules

      For Currentdisplay = 1 To 8

                 Helper = Currentmodule * 8
                 Helper = Helper - 8
                 Helper = Helper + Currentdisplay

                 Set Sr_oe

                 Shiftout Sr_pin , Sr_clk , Displaydata(helper) , 0
                 Shiftout Sr_pin , Sr_clk , Currentdisp , 0

                 Set Sr_set
                 Reset Sr_set

                 Reset Sr_oe


                 If Currentdisp < 128 Then
                    Currentdisp = Currentdisp * 2
                 Else
                    Currentdisp = 1

                    'Zum Schluss noch Nullen rauskippen, damit das letzte Display nicht dauernd an bleibt!
                    Shiftout Sr_pin , Sr_clk , Zero , 0
                 End If

                Waitus 100                                  '200

      Next


      If Currentmodule = Maxmodules Then
         Set Cnt_rst
         Reset Cnt_rst

         'Shiftout Sr_pin , Sr_clk , Zero , 0
      Elseif Currentmodule >= 1 Then
         Set Cnt_clk
         Reset Cnt_clk
      End If

 Next

Start Timer1

Return