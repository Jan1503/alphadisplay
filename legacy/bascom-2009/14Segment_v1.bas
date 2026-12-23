$regfile = "m32def.dat"                                     ' specify the used micro
$crystal = 16000000                                         ' used crystal frequency
$hwstack = 96                                               ' default use 32 for the hardware stack
$swstack = 96                                               ' default use 10 for the SW stack
$framesize = 96
$baud = 9600

Ddra = &B11111111

Sr_clk Alias Porta.3                                        'SHIFTOUT CLK-Pin = CLOCK
Sr_set Alias Porta.2                                        'SHIFTOUT STROBE-Pin = Strobe, Latch out
Sr_pin Alias Porta.0                                        'SHIFTOUT DATA-Pin = Serial In
Sr_oe Alias Porta.1                                         'Output Enable

Cnt_clk Alias Porta.4
Cnt_rst Alias Porta.5

Declare Sub Displaytextrow(byval Text As String , Byval Row As Byte)
Declare Sub Displaychar(byval Char As String , Byval Disp As Byte)
Declare Function Getcharacter(byval Char As String) As Integer

Declare Sub Displaytextmodule(byval Text As String , Byval Module As Byte)
Declare Sub Displaytext(byval Text As String , Byval Disp As Byte)

Declare Sub Displayscrolltextmodule(byval Text As String , Byval Module As Byte , Byval Speed As Byte , Byval Duration As Byte)
Declare Sub Displayscrolltextrow(byval Text As String , Byval Row As Byte , Byval Speed As Byte , Byval Duration As Byte)

Declare Sub Lamptest
Declare Sub Cleardisplay

Declare Sub Info()
Declare Sub Welcome
Declare Sub Cmdparse(byval Strcommand As String)

'Config Serialin = Buffered , Size = 70 , Bytematch = 13


Config Timer1 = Timer , Prescale = 1

On Timer1 Displaymux
Timer1 = 30000
Enable Timer1


'Config Timer0 = Timer , Prescale = 8
'On Timer0 Parser
'Timer0 = 250
'Enable Timer0


'On Urxc Onrxd
'Enable Urxc

Config Twislave = &H70 , Btr = 20 , Bitrate = 400000

Enable Interrupts

Config Clock = Soft , Gosub = Sectic
Config Date = Dmy , Separator = /

Time$ = "13:50:00"
Date$ = "15.02.09"


Dim Char0 As Integer , Char1 As Integer , Char2 As Integer , Char3 As Integer , Char4 As Integer , Char5 As Integer , Char6 As Integer , Char7 As Integer
Dim Char8 As Integer , Char9 As Integer

Dim Chara As Integer , Charb As Integer , Charc As Integer , Chard As Integer , Chare As Integer , Charf As Integer , Charg As Integer
Dim Charh As Integer , Chari As Integer , Charj As Integer , Chark As Integer , Charl As Integer , Charm As Integer , Charn As Integer
Dim Charo As Integer , Charp As Integer , Charq As Integer , Charr As Integer , Chars As Integer , Chart As Integer , Charu As Integer
Dim Charv As Integer , Charw As Integer , Charx As Integer , Chary As Integer , Charz As Integer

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

Dim Value As Integer

Dim Bhideclock As Byte , Bhidedate As Byte

Dim Binput As Byte

Binput = 0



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

Dim Cntdwn As Integer
Dim Strcntdwn As String * 2

Dim Ebclockstart As Eram Byte , Bclockstart As Byte
Dim Ebdatestart As Eram Byte , Bdatestart As Byte

Dim Strcom As Byte

Cntdwn = 14
Bhideclock = 1
Bhidedate = 1

If Ebclockstart = 255 Or Ebclockstart > 73 Then Ebclockstart = 1 : Bclockstart = Ebclockstart
If Ebdatestart = 255 Or Ebdatestart > 73 Then Ebdatestart = 17 : Bdatestart = Ebdatestart

Print "GO"


'Display welcome-message
Call Welcome

Waitms 600

'Clear the entire display
Call Cleardisplay

'Display Entering Automatic Mode
Do

   If Binput = 1 Then Goto Main

   If Cntdwn < 10 Then
     Strcntdwn = "0" + Str(cntdwn)
   Else
     Strcntdwn = Str(cntdwn)
   End If

   Call Displaytextrow( "----------------" , 1)
   Call Displaytextrow( ":automatic-mode:" , 2)
   Call Displaytextrow( ":      in      :" , 3)
   Call Displaytext( ":" , 49)
   Call Displaytext(strcntdwn , 52)
   Call Displaytext( "seconds  :" , 55)
   Call Displaytextrow( "----------------" , 5)

Loop Until Cntdwn = 0

Automatic:

'Clear the entire display
Call Cleardisplay

'Automatic/Demo-Mode

   Dim Run1 As Byte , Run2 As Byte

   For Run1 = 1 To 16
       Call Displaychar( "*" , Run1)
       Waitms 10

       'If Inkey() > 0 Then Exit Do
   Next

   Call Displaychar( "*" , 32)
   Waitms 10
   Call Displaychar( "*" , 48)
   Waitms 10
   Call Displaychar( "*" , 64)
   Waitms 10

   For Run1 = 80 To 65 Step -1
       Call Displaychar( "*" , Run1)
       Waitms 10

       'If Inkey() > 0 Then Exit Do
   Next

   Call Displaychar( "*" , 49)
   Waitms 10
   Call Displaychar( "*" , 33)
   Waitms 10
   Call Displaychar( "*" , 17)
   Waitms 10

   Run2 = 63

   For Run1 = 18 To 31
       Call Displaychar( "*" , Run2)
       Call Displaychar( "*" , Run1)
       Waitms 10
       Decr Run2

       'If Inkey() > 0 Then Exit Do
   Next

   Run2 = 47

   For Run1 = 34 To 40
       Call Displaychar( "*" , Run2)
       Call Displaychar( "*" , Run1)
       Waitms 10
       Decr Run2

       'If Inkey() > 0 Then Exit Do
   Next

   Run2 = 40

   For Run1 = 41 To 47
       Call Displaychar( " " , Run2)
       Call Displaychar( " " , Run1)
       Waitms 10

       Decr Run2
       'If Inkey() > 0 Then Exit Do
   Next

   Run2 = 63

   For Run1 = 18 To 31
       Call Displaychar( " " , Run2)
       Call Displaychar( " " , Run1)
       Waitms 10

       Decr Run2
       'If Inkey() > 0 Then Exit Do
   Next

   Call Displaychar( " " , 32)
   Waitms 10
   Call Displaychar( " " , 48)
   Waitms 10
   Call Displaychar( " " , 64)
   Waitms 10

   For Run1 = 80 To 65 Step -1
       Call Displaychar( " " , Run1)
       Waitms 10

       'If Inkey() > 0 Then Exit Do
   Next

   Call Displaychar( " " , 49)
   Waitms 10
   Call Displaychar( " " , 33)
   Waitms 10
   Call Displaychar( " " , 17)
   Waitms 10

   For Run1 = 1 To 16
       Call Displaychar( " " , Run1)
       Waitms 10

       'If Inkey() > 0 Then Exit Do
   Next









   For Run1 = 1 To 16
       Call Displaychar( "-" , Run1)
       Waitms 10

       'If Inkey() > 0 Then Exit Do
   Next

   Call Displaychar( ":" , 32)
   Waitms 10
   Call Displaychar( ":" , 48)
   Waitms 10
   Call Displaychar( ":" , 64)
   Waitms 10

   For Run1 = 80 To 65 Step -1
       Call Displaychar( "-" , Run1)
       Waitms 10

       'If Inkey() > 0 Then Exit Do
   Next

   Call Displaychar( ":" , 49)
   Waitms 10
   Call Displaychar( ":" , 33)
   Waitms 10
   Call Displaychar( ":" , 17)
   Waitms 10


Do

  'Call Displaytext(time$ , 21)
  'Call Displaytext(date$ , 53)

Loop                                                        ' Until Binput = 1





Dim Scroll As String * 70





Serial0charmatch:

Stop Timer1


Input Scroll

Print Scroll

Start Timer1


Return

















'******************************
'*********** MAIN *************
'******************************

Main:

Call Cleardisplay

Cmdparser:
Print "Please enter a command or type 'help' for a list of available commands"

'Dim Strcom As Byte
Dim Strcom2 As String * 80


Dim Strinput As String * 1



Strcom = 0
Strcom2 = ""

Print ">>> " ;
Do
  'If Bhideclock = 0 Then Call Displaytext(time$ , Bclockstart)
  'If Bhidedate = 0 Then Call Displaytext(date$ , Bdatestart)

'(
  If Ischarwaiting() = 1 Then

  'Stop Timer1


      Strcom = Inkey()

      Strcom2 = Strcom2 + Chr(strcom)
      If Strcom > 0 Then Print Chr(strcom) ;
      If Strcom = 13 Then
         Print ""
         Print "Command: " ; Strcom2
         'Call Cmdparse(strcom2)
         'Start Timer1
         Strcom2 = ""
      End If

  'Start Timer0


  End If
')




Loop

'+++++++++++++++++++++++++++
'++                       ++
'++    Command-Parser     ++
'++                       ++
'+++++++++++++++++++++++++++

Sub Cmdparse(byval Strcommand As String)
  Strcommand = Trim(strcommand)
  Dim Strcomlen As Byte
  Strcomlen = Len(strcommand) - 1
  Strcommand = Mid(strcommand , 1 , Strcomlen)

  Print "Recvd. Command: " ; Strcommand
  Print "Command-Length: " ; Len(strcommand)

  If Mid(strcommand , 1 , 4) = "help" Then
     Print "Available commands:"
     Print ""
     Print "reset:                   Resets the microprocessor."
     Print "info:                    Displays some system and copyright informations."
     Print "ledclear:                Clears the entire display."
     Print "showtext [display]" ; Chr(34) ; "text" ; Chr(34) ; ":Displays the entered text on the display."
     Print "showtime [display]:      Shows the Time. Opt.: set location on display."
     Print "showdate [display]:      Shows the Date. Opt.: set location on display."
     Print "hidetime:                Hides the Time."
     Print "hidedate:                Hides the Date."
     Print "demo:                    Re-enters automatic-mode."
     Print "settime hh:mm:           Sets the time for the internal clock."
     Print "setdate dd.mm.yy:        Sets the date for the internal clock."
  Elseif Mid(strcommand , 1 , 5) = "reset" Then
     Goto 0
  Elseif Mid(strcommand , 1 , 4) = "info" Then
     Call Info
  Elseif Mid(strcommand , 1 , 8) = "ledclear" Then
     Call Cleardisplay
  Elseif Mid(strcommand , 1 , 10) = "scrolltext" Then
     'Enable Timer0
  Elseif Mid(strcommand , 1 , 4) = "demo" Then
     Goto Automatic
  Elseif Mid(strcommand , 1 , 8) = "showtime" And Len(strcommand) > 8 Then
     Dim Strclocklocation As String * 2
     Strclocklocation = Mid(strcommand , 10 , 2)

     Call Displaytext( "        " , Bclockstart)

     If Val(strclocklocation) > 0 Then Bclockstart = Val(strclocklocation)
     Ebclockstart = Bclockstart

     Bhideclock = 0
  Elseif Mid(strcommand , 1 , 8) = "showdate" And Len(strcommand) > 8 Then
     Dim Strdatelocation As String * 2
     Strdatelocation = Mid(strcommand , 10 , 2)

     Call Displaytext( "        " , Bdatestart)

     If Val(strdatelocation) > 0 Then Bdatestart = Val(strdatelocation)

     Ebdatestart = Bdatestart

     Bhidedate = 0
  Elseif Mid(strcommand , 1 , 8) = "showtime" Then
     Bhideclock = 0
  Elseif Mid(strcommand , 1 , 8) = "hidetime" Then
     Bhideclock = 1
     Call Displaytext( "        " , Bclockstart)
  Elseif Mid(strcommand , 1 , 8) = "showdate" Then
     Bhidedate = 0
  Elseif Mid(strcommand , 1 , 8) = "hidedate" Then
     Bhidedate = 1
     Call Displaytext( "        " , Bdatestart)
  Elseif Mid(strcommand , 1 , 7) = "settime" Then
     Dim Strtime As String * 5
     Strtime = Mid(strcommand , 8)
     Strtime = Trim(strtime)
     If Len(strtime) = 5 Then
        Time$ = Strtime + ":00"
        Print "Time set to " ; Time$
     Else
        Print "Format invalid. Please use hh:mm as format."
     End If
  Elseif Mid(strcommand , 1 , 7) = "setdate" Then
     Dim Strdate As String * 8
     Strdate = Mid(strcommand , 8)
     Strdate = Trim(strdate)
     If Len(strdate) = 8 Then
        Date$ = Strdate
        Print "Date set to " ; Date$
     Else
        Print "Format invalid. Please use dd.mm.yy as format."
     End If
  Elseif Mid(strcommand , 1 , 8) = "showtext" Then
     Dim Strtextlocation As String * 2
     Strtextlocation = Mid(strcommand , 10 , 2)
     Dim Btextlocation As Byte
     Btextlocation = Val(strtextlocation)

     Dim Strtext As String * 70
     Dim Intindex As Byte , Intendindex As Byte , Btextlength As Byte
     Strchar = Chr(34)
     Intindex = Instr(strcommand , Strchar)
     Incr Intindex

     Intendindex = Instr(intindex , Strcommand , Strchar)
     Btextlength = Intendindex - Intindex

     Print Intendindex
     Print Btextlength

     Strtext = Mid(strcommand , Intindex , Btextlength)
     Print Strtext


     Call Displaytext(strtext , Btextlocation)

  Elseif Strcommand = "" Then
  Else
     Print "Unknown command. Please try again."
  End If
'Loop
  Print ">>> " ;
End Sub




Sectic:

If Cntdwn > 0 Then
   Decr Cntdwn
End If


Return





















Do

Loop
'(


'Call Displaytextrow( "****************" , 1)
Call Displaytextrow( "* alphadisplay *" , 1)
Call Displaytextrow( "* ------------ *" , 2)
Call Displaytextrow( "* copyright 09 *" , 3)
Call Displaytextrow( "*    j.r.w.    *" , 4)
Call Displaytextrow( "* firmware 1.0 *" , 5)

'Call Displaytext( "alles klar hier" , 1)





'Wait 1

 'Call Lamptest



'Call Displaytextrow( "Text in Zeile 1234" , 1)
'Call Displaytextrow( "Text in 2" , 2)


 'Call Displayscrolltextmodule( "Dieser Text soll scrollen." , 2 , 50 , 1)

 'Waitms 300

 'Waitms 300
Loop
')







Dim Textlength As Byte
Dim Startindex As Byte
Dim Temptext As String * 1
Dim Currentindex As Byte


Dim Index As Byte
Dim Rounds As Byte
Dim Count As Byte
Dim Scrolltext As String * 75



Sub Displayscrolltextrow(byval Text As String , Byval Row As Byte , Byval Speed As Byte , Byval Duration As Byte)

   Index = 1
   Rounds = 1
   Count = 0

   Do

      Scrolltext = "                " + Text + "        "

      Textlength = Len(scrolltext) - 6

      For Startindex = 1 To 16

          Temptext = Mid(scrolltext , Index , 1 )

          Currentindex = Row * 16
          Currentindex = Currentindex - 16
          Currentindex = Currentindex + Startindex

          'Displaydata(currentindex) = Getcharacter(temptext)
          If Temptext = "." Then
             If Displaydata(currentindex - 1) <> Charspace Then

                Displaydata(currentindex - 1) = Displaydata(currentindex - 1) + Charpoint       'Helper5

             End If

             Displaydata(currentindex) = Charspace

          Else
             Displaydata(currentindex) = Getcharacter(temptext)
          End If

          Incr Index

      Next

      Incr Rounds

      Waitms Speed

      Index = Rounds

      If Index = Textlength Then
         Incr Count
         Index = 1
         Rounds = 1
      End If

   Loop Until Count = Duration

End Sub





Sub Displayscrolltextmodule(byval Text As String , Byval Module As Byte , Byval Speed As Byte , Byval Duration As Byte)

   Index = 1
   Rounds = 1
   Count = 0

   Do

      Scrolltext = "        " + Text + "        "

      Textlength = Len(scrolltext) - 6

      For Startindex = 1 To 8

          Temptext = Mid(scrolltext , Index , 1 )

          Currentindex = Module * 8
          Currentindex = Currentindex - 8
          Currentindex = Currentindex + Startindex

          If Temptext = "." Then
             If Displaydata(currentindex - 1) <> Charspace Then

                Displaydata(currentindex - 1) = Displaydata(currentindex - 1) + Charpoint       'Helper5

             End If

             Displaydata(currentindex) = Charspace

          Else
             Displaydata(currentindex) = Getcharacter(temptext)
          End If

          Incr Index

      Next

      Incr Rounds

      Waitms Speed

      Index = Rounds

      If Index = Textlength Then
         Incr Count
         Index = 1
         Rounds = 1
      End If

   Loop Until Count = Duration

End Sub




Sub Lamptest

    For Index = 1 To 80
        Displaydata(index) = Lamptest
    Next

End Sub

Sub Cleardisplay

    For Index = 1 To 80
        Displaydata(index) = Charspace
    Next

End Sub



'Display's the provided text starting at a given row. Text which exceeds 16 chars will be truncated.
Sub Displaytextrow(byval Text As String , Byval Row As Byte)
    Dim Helper5 As Byte



   Textlength = Len(text)

   If Textlength > 16 Then Textlength = 16

   For Startindex = 1 To Textlength
       Temptext = Mid(text , Startindex , 1)

       Currentindex = Row * 16
       Currentindex = Currentindex - 16
       Currentindex = Currentindex + Startindex

       'Displaydata(currentindex) = Getcharacter(temptext)

       If Temptext = "." Then
             If Displaydata(currentindex - 1) <> Charspace Then

                Displaydata(currentindex - 1) = Displaydata(currentindex - 1) + Charpoint       'Helper5

             End If

             Helper5 = Startindex + 1

             Temptext = Mid(text , Helper5 , 1)
             Displaydata(currentindex) = Getcharacter(temptext)


          Else
             Displaydata(currentindex) = Getcharacter(temptext)
          End If
       Next

End Sub

'Display's the provided text on a given module. Text which exceeds eight chars will be truncated.
Sub Displaytextmodule(byval Text As String , Byval Module As Byte)

   Textlength = Len(text)

   If Textlength > 8 Then Textlength = 8

   For Startindex = 1 To Textlength
       Temptext = Mid(text , Startindex , 1)

       Currentindex = Module * 8
       Currentindex = Currentindex - 8
       Currentindex = Currentindex + Startindex

       'Displaydata(currentindex) = Getcharacter(temptext)

       If Temptext = "." Then
             If Displaydata(currentindex - 1) <> Charspace Then

                Displaydata(currentindex - 1) = Displaydata(currentindex - 1) + Charpoint       'Helper5

             End If

             Displaydata(currentindex) = Charspace

       Else
             Displaydata(currentindex) = Getcharacter(temptext)
       End If

   Next

End Sub

'Display's the provided text starting at a given display. It extends to the next module if longer than eight chars.
Sub Displaytext(byval Text As String , Byval Disp As Byte)


'Print Text


Textlength = Len(text)

'Print Textlength


   For Startindex = 1 To Textlength
       Temptext = Mid(text , Startindex , 1)

       Currentindex = Disp + Startindex
       Decr Currentindex

       'Displaydata(currentindex) = Getcharacter(temptext)

       If Temptext = "." Then
             If Displaydata(currentindex - 1) <> Charspace Then

                Displaydata(currentindex - 1) = Displaydata(currentindex - 1) + Charpoint       'Helper5

             End If

             Displaydata(currentindex) = Charspace

       Else
             Displaydata(currentindex) = Getcharacter(temptext)
       End If

   Next

End Sub

'Display's a single character on the specified display.
Sub Displaychar(byval Char As String , Byval Disp As Byte)

    Displaydata(disp) = Getcharacter(char)

End Sub

Sub Welcome
    Call Displaytextrow( "* alphadisplay *" , 1)
    Call Displaytextrow( "* ------------ *" , 2)
    Call Displaytextrow( "* copyright 09 *" , 3)
    Call Displaytextrow( "*    j.r.w.    *" , 4)
    Call Displaytextrow( "* firmware 1.0 *" , 5)
End Sub


Sub Info
    Print "***************************************"
    Print "*** Alphanumeric-Display-Controller ***"
    Print "*** ------------------------------- ***"
    Print "*** This software controls an 80 -  ***"
    Print "*** alphanumeric-character-display. ***"
    Print "*** The digits are ordered in 5x16  ***"
    Print "*** matrix and can be managed thru  ***"
    Print "*** bluetooth or serial connection. ***"
    Print "*** All hard- and software are (c)  ***"
    Print "***       2009 J.R.W.               ***"
    Print "***       Firmware-Ver. 1.0         ***"
    Print "***************************************"
    Print ""
End Sub



'Returns the integer-value of a given string character.
Function Getcharacter(byval Char As String) As Integer

   Dim Tempchar As String * 1
   Dim Dispchar As Integer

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

       Case "Ä" : Dispchar = Chara
       Case "Ü" : Dispchar = Charu
       Case "Ö" : Dispchar = Charo
       Case "ß" : Dispchar = Chars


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


 Dim Blub As Byte
 Blub = 0

 Dim Disp As Byte , Value1 As Byte
 Dim Dispaddress As Byte , Dispdata As Byte
 Dim Strvalue As String * 1



 Dispaddress = 0
 Dispdata = 0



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
   Print "received : " ; Twi

   If Twi = 0 And Dispaddress = 0 Then
      'Display
      Dispaddress = 1
   Elseif Dispaddress = 1 Then
      Disp = Twi
      Dispaddress = 0

      Print "Display: " ; Disp

   Else
      Value1 = Twi
      Strvalue = Chr(value1)

      Print "Value: " ; Strvalue

      Displaydata(disp) = Getcharacter(strvalue)

   End If














Return

'this label is called when the master receives data and needs a byte
'the variable twi_btr is a byte variable that holds the index of the needed byte
'so when sending multiple bytes from an array, twi_btr can be used for the index
Twi_master_needs_byte:
  Print "Master needs byte : " ; Twi_btr
  Twi = 65                                                  ' twi must be filled with a value
Return


'when the mast has all bytes received this label will be called
Twi_master_need_nomore_byte:
  Print "Master does not need anymore bytes"
Return

Twi_addressed_gowrite:
  Print "The master has addressed the slave and will now continue to receive data from the slave."
Return









Displaymux:
Stop Timer1

 For Currentmodule = 1 To Maxmodules

       'Strcom = Inkey()

      For Currentdisplay = 1 To 8
'(
                  Strcom = Inkey()

      Strcom2 = Strcom2 + Chr(strcom)
      If Strcom > 0 Then Print Chr(strcom) ;
      If Strcom = 13 Then
         Binput = 1
         Print ""
         Print "Command: " ; Strcom2
         Call Cmdparse(strcom2)
         'Start Timer1
         Strcom2 = ""
         'Binput = 0

      End If
')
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